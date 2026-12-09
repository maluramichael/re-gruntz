// Schaufenster (HANDBUCH.md Abschnitt 31, -showcase): der Kampagnenfahrer spielt das Spiel sichtbar in einer Kachel.
// Der Fahrer blockiert und ruft nach jedem Schritt der Session den Zuschauer (Screen::frame): der zeichnet, nimmt die
// Tempotasten, wartet bis zum nächsten Bild und meldet Esc oder Schließen. Regeln ohne Fenster: flow/showcase.h.
// Das Fenster nimmt nie den Fokus, kennt kein Vollbild, fängt die Maus nicht und liest und schreibt keine ini; echte
// Eingaben ändern den Lauf nicht (nur die Tempotasten, nicht mit Ton). Am Ende steht das Schlussbild etwa 10 Sekunden,
// dann endet das Spiel von selbst (-showcase-hold: erst beim Schließen).
#include <windows.h>

#include <algorithm>
#include <memory>
#include <string>

#include "app.h"
#include "assets/rez_archive.h"
#include "audio_sink.h"
#include "core/file.h"
#include "core/log.h"
#include "flow/campaign_player.h"
#include "flow/pointer.h"
#include "flow/route.h"
#include "flow/session.h"
#include "flow/showcase.h"
#include "frontend/font.h"
#include "gfx/surface.h"
#include "platform/window.h"

namespace gruntz {
namespace {

using playthrough::kLevels;
using playthrough::kStepMs;

constexpr uint32_t kCaptionColor = 0xFFFFE060u;
// So weit darf das Zeichnen hinter der Uhr liegen, bevor sie nachgestellt wird (Fenster verschoben, Rechner voll).
constexpr double kMaxLagSeconds = 0.1;

class Screen {
public:
    Screen(const Options& opt, Window& window, Session& session, const BitmapFont* font)
        : opt_(opt),
          window_(window),
          session_(session),
          font_(font),
          screen_(opt.width, opt.height),
          speed_(opt.showcase_speed),
          sound_(opt.showcase_sound && opt.showcase_speed == 1) {}

    void set_caption(const std::string& text) { caption_ = text; }
    int speed() const { return speed_; }

    // Nach jedem Schritt der Session. false: der Lauf soll enden (Esc, Schließen).
    bool frame(Session& s) {
        if (!window_.pump_messages() || window_.key_down(VK_ESCAPE)) return false;
        if (!sound_)
            for (const int direction : window_.take_speed_steps()) speed_ = showcase_speed_step(speed_, direction);
        const bool film = s.movie() != nullptr;
        const double step = showcase_step_seconds(kStepMs, speed_, film, sound_);
        const int effective = film && !sound_ ? std::max(speed_, kShowcaseFilmSpeed) : speed_;
        if (showcase_draws_every_step(effective) || seconds() >= next_draw_) {
            const double begin = seconds();
            draw();
            next_draw_ = seconds() + showcase_present_gap(seconds() - begin);
        }
        due_ += step;
        if (seconds() - due_ > kMaxLagSeconds) due_ = seconds();
        while (seconds() < due_) {
            if (!window_.pump_messages() || window_.key_down(VK_ESCAPE)) return false;
            Sleep(1);
        }
        return true;
    }

    // Schlussbild stehen lassen; Esc und Schließen beenden sofort.
    void finish(const std::string& text) {
        caption_ = text;
        const double end = seconds();
        while (window_.pump_messages() && !window_.key_down(VK_ESCAPE) &&
               (opt_.showcase_hold || seconds() - end < kShowcaseLinger)) {
            draw();
            Sleep(50);
        }
    }

private:
    double seconds() const { return clock_.seconds(); }

    void draw() {
        const ViewFit fit = fit_view(window_.width(), window_.height(), opt_.width, opt_.height, opt_.integer_scale);
        if (fit.view_w != screen_.width() || fit.view_h != screen_.height()) {
            screen_ = Surface(fit.view_w, fit.view_h);
            session_.set_size(fit.view_w, fit.view_h);
        }
        session_.draw(screen_);
        if (font_ && !caption_.empty()) {
            const std::string text = caption_ + ", " + showcase_speed_caption(speed_);
            const int w = font_->text_width(text) + 8;
            screen_.fill_rect(screen_.width() - w, 0, w, font_->height() + 6, 0x00101010u);
            font_->draw(screen_, screen_.width() - w + 4, 3, text, kCaptionColor);
        }
        window_.present(screen_, fit.dest_x, fit.dest_y, fit.dest_w, fit.dest_h);
    }

    const Options& opt_;
    Window& window_;
    Session& session_;
    const BitmapFont* font_;
    Surface screen_;
    Clock clock_;
    std::string caption_;
    int speed_;
    const bool sound_;
    double due_ = 0, next_draw_ = 0;
};

// Außenmaß der Kachel: aus -showcase-window, sonst das Fenster, in dem das Bild genau -res groß ist.
Window::Tile tile_of(const Options& opt) {
    Window::Tile t;
    if (!opt.showcase_window.empty() && parse_showcase_tile(opt.showcase_window, t.x, t.y, t.w, t.h)) return t;
    if (!opt.showcase_window.empty()) throw std::runtime_error("-showcase-window: x,y,b,h erwartet");
    RECT rc = {0, 0, opt.width, opt.height};
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    t.x = t.y = 80;
    t.w = rc.right - rc.left;
    t.h = rc.bottom - rc.top;
    return t;
}

}  // namespace

int run_showcase(const Options& opt, const GameData& data) {
    // Schnelle Uhr für Sleep(1) und die Pausen zwischen den Bildern.
    timeBeginPeriod(1);
    const Window::Tile tile = tile_of(opt);
    Window window("Gruntz (re-gruntz) Autopilot", opt.width, opt.height, true, &tile);
    window.set_escape_closes(false);
    std::unique_ptr<DeviceSink> sink;
    if (opt.showcase_sound && opt.showcase_speed == 1) sink = std::make_unique<DeviceSink>(window.handle(), data);
    Session session(data, opt.width, opt.height, sink.get());
    session.set_menu_allowed(false);
    session.set_blur_borders(opt.blur_borders);
    session.set_progress_file(
        std::string());  // Fortschritt nur im Speicher: wie ein neues Spiel, nichts auf der Platte
    std::unique_ptr<BitmapFont> font;
    try {
        font = std::make_unique<BitmapFont>(BitmapFont::load(path_join(opt.data_dir, "TINY.FNT")));
    } catch (const std::exception&) {
        log_line("Schaufenster: TINY.FNT fehlt, keine Einblendung");
    }
    Screen screen(opt, window, session, font.get());
    playthrough::CampaignPlayer player(session, [&screen](Session& s) { return screen.frame(s); });
    const std::string routes = path_join(exe_directory(), "routes");

    int won = 0, helps = 0;
    try {
        // Titelbilder und Vorspann laufen im Zeitraffer durch (kShowcaseFilmSpeed), erst dann beginnt das Spielen.
        screen.set_caption("Vorspann");
        session.play_movies({"LOGO", "INTRO"});
        while (session.movie()) player.frames(kStepMs);
        for (int i = 0; i < kLevels; ++i) {
            const std::string name = i < 4 ? "Training " + std::to_string(i + 1) : "Level " + std::to_string(i - 3);
            const std::string label = name + " (" + std::to_string(i + 1) + "/" + std::to_string(kLevels) + ")";
            const std::vector<std::string> route =
                playthrough::read_lines(path_join(routes, playthrough::route_file(i)));
            if (route.empty()) {
                screen.set_caption(label + ": noch keine Route, übersprungen, Hilfen: " + std::to_string(helps));
                player.frames(1500);
                continue;
            }
            screen.set_caption(label + ", Hilfen: " + std::to_string(helps));
            // Weiter über die Menüs, wenn das Spiel das Level anbietet; sonst direkt (das zählt als Hilfe).
            bool started = !session.level() && player.menu_to_level(i);
            if (!started) {
                session.start_level(playthrough::level_file(i));
                started = session.level() != nullptr;
                ++helps;
                screen.set_caption(label + ", Hilfen: " + std::to_string(helps));
            }
            std::string why;
            if (started && player.play_level(i, route, false, why)) {
                ++won;
            } else {
                log_line("Schaufenster: %s nicht gewonnen: %s", label.c_str(), why.c_str());
                screen.set_caption(label + ": nicht gewonnen, Hilfen: " + std::to_string(helps));
                player.frames(1500);
                player.leave_level();
            }
        }
        // Abspann nach Level 32, dann das Schlussbild.
        for (int t = 0; session.movie() && t < 20 * 60 * 1000; t += kStepMs) player.frames(kStepMs);
        screen.finish(showcase_end_caption(won, kLevels, helps));
    } catch (const playthrough::Aborted&) {
        log_line("Schaufenster: abgebrochen (Esc oder Fenster geschlossen)");
    }
    log_line("Schaufenster: %d von %d Leveln, Hilfen: %d", won, kLevels, helps);
    timeEndPeriod(1);
    return 0;
}

}  // namespace gruntz
