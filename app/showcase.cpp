// Schaufenster (HANDBUCH.md Abschnitt 31, -showcase): der Kampagnenfahrer spielt das Spiel sichtbar in einer Kachel.
// Der Fahrer blockiert und ruft nach jedem Schritt der Session den Zuschauer (Screen::frame): der zeichnet, nimmt die
// Tempotasten, wartet bis zum nächsten Bild und meldet Esc oder Schließen. Regeln ohne Fenster: flow/showcase.h.
// Das Fenster nimmt nie den Fokus, kennt kein Vollbild, fängt die Maus nicht und liest und schreibt keine ini; echte
// Eingaben ändern den Lauf nicht (nur die Tempotasten, nicht mit Ton). Am Ende steht das Schlussbild etwa 10 Sekunden,
// dann endet das Spiel von selbst (-showcase-hold: erst beim Schließen).
// -showcase-record <datei.mp4> (Abschnitt 42): derselbe Fahrer ohne Fenster und Tongerät, jedes Bild geht an ffmpeg,
// die Ansicht ist die des Fensters in 1920x1080, oben rechts steht der Schritt der Route.
#include <algorithm>
#include <memory>
#include <optional>
#include <string>

#include "app.h"
#include "assets/rez_archive.h"
#include "audio/mixer_config.h"
#include "audio_sink.h"
#include "core/file.h"
#include "core/log.h"
#include "flow/campaign_player.h"
#include "flow/level_play.h"
#include "flow/no_music_sink.h"
#include "flow/pointer.h"
#include "flow/route.h"
#include "flow/session.h"
#include "flow/showcase.h"
#include "frontend/font.h"
#include "gfx/surface.h"
#include "platform/win_types.h"
#include "platform/window.h"
#include "re/clock.h"
#include "re/video_recorder.h"
#include "recorder.h"

namespace gruntz {
namespace {

using playthrough::kLevels;
using playthrough::kStepMs;

constexpr uint32_t kCaptionColor = 0xFFFFE060u;
// So weit darf das Zeichnen hinter der Uhr liegen, bevor sie nachgestellt wird (Fenster verschoben, Rechner voll).
constexpr double kMaxLagSeconds = 0.1;

// Wer zusieht: das Fenster (Screen) oder die Aufnahme (Film).
struct Viewer {
    Viewer() = default;
    Viewer(const Viewer&) = delete;
    Viewer& operator=(const Viewer&) = delete;
    Viewer(Viewer&&) = delete;
    Viewer& operator=(Viewer&&) = delete;
    virtual ~Viewer() = default;
    // Nach jedem Schritt der Session. false: der Lauf soll enden.
    virtual bool frame(Session& s) = 0;
    virtual void finish(const std::string& text) = 0;
    virtual void set_caption(const std::string& text) = 0;
    virtual void set_step(const std::string& /*text*/) {}
};

class Screen : public Viewer {
public:
    Screen(const Options& opt, Window& window, Session& session, const BitmapFont* font)
        : opt_(opt),
          window_(window),
          session_(session),
          font_(font),
          screen_(opt.width, opt.height),
          speed_(opt.showcase_speed),
          sound_(opt.showcase_sound && opt.showcase_speed == 1) {}

    void set_caption(const std::string& text) override { caption_ = text; }

    // false auch bei Esc oder Schließen.
    bool frame(Session& s) override {
        if (!window_.pump_messages() || window_.key_down(VK_ESCAPE)) return false;
        if (!sound_)
            for (const int direction : window_.take_speed_steps()) speed_ = showcase_speed_step(speed_, direction);
        const bool film = s.movie() != nullptr;
        const double step =
            showcase_step_seconds(kStepMs, speed_, film ? Scene::Movie : Scene::Game, sound_ ? Sound::On : Sound::Off);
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
            re::sleep_ms(1);
        }
        return true;
    }

    // Schlussbild stehen lassen; Esc und Schließen beenden sofort.
    void finish(const std::string& text) override {
        caption_ = text;
        const double end = seconds();
        while (window_.pump_messages() && !window_.key_down(VK_ESCAPE) &&
               (opt_.showcase_hold || seconds() - end < kShowcaseLinger)) {
            draw();
            re::sleep_ms(50);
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
        const double now = seconds();
        if (LevelPlay* level = session_.level()) level->ease_camera(int((now - eased_) * 1000));
        eased_ = now;
        session_.draw(screen_);
        if (font_ && !caption_.empty()) {
            const std::string text = caption_ + ", " + showcase_speed_caption(speed_);
            const int w = font_->text_width(text) + 8;
            screen_.fill_rect(screen_.width() - w, 0, w, font_->height() + 6, 0x00101010u);
            font_->draw(screen_, screen_.width() - w + 4, 3, text, kCaptionColor);
        }
        take_shot();
        window_.present(screen_, fit.scale > 0);
    }

    // -shot <datei> mit -shot-at <s>: das Bild samt Einblendung einmal speichern (Belege für Berichte, kein Abzug
    // vom Bildschirm).
    void take_shot() {
        if (opt_.shot_path.empty() || shot_done_ || seconds() < opt_.shot_at) return;
        screen_.save_bmp(opt_.shot_path);
        log_line("Bild gespeichert: %s", opt_.shot_path.c_str());
        shot_done_ = true;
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
    double due_ = 0, next_draw_ = 0, eased_ = 0;
    bool shot_done_ = false;
};

// Ohne Fenster: die Ansicht, die ein Fenster von 1920x1080 hätte.
ViewFit record_view(const Options& opt) {
    return fit_view(1920, 1080, opt.width, opt.height, opt.integer_scale);
}

// Die Aufnahme: ein Videobild je 1000/30 ms Videozeit, bei -showcase-speed entsprechend mehr Spielzeit je Bild. Der Ton
// läuft in Videozeit, bleibt also in normaler Tonhöhe.
class Film : public Viewer {
public:
    Film(const Options& opt, Session& session, RecordSink& sink, const BitmapFont* font)
        : session_(session),
          sink_(sink),
          font_(font),
          screen_(record_view(opt).view_w, record_view(opt).view_h),
          span_(1000.0 / kRecordFps * opt.record_speed) {
        session_.set_size(screen_.width(), screen_.height());
        re::VideoFormat format;
        format.width = screen_.width();
        format.height = screen_.height();
        format.fps = kRecordFps;
        format.audio_rate = kMixerRate;
        format.pixels = "bgr0";
        if (!video_.open(opt.record_path, format)) throw std::runtime_error("Aufnahme: " + video_.error());
    }

    void set_caption(const std::string& text) override {
        // Zeitmarken für die Kapitel der Videobeschreibung.
        log_line("Aufnahme: ab %d s: %s", int(video_.frames() / kRecordFps), text.c_str());
        caption_ = text;
        step_.clear();
    }
    void set_step(const std::string& text) override { step_ = text; }

    bool frame(Session& /*s*/) override {
        for (due_ += kStepMs; due_ >= span_; due_ -= span_) picture();
        return true;
    }

    void finish(const std::string& text) override {
        set_caption(text);
        for (int i = 0; i < int(kShowcaseLinger * kRecordFps); ++i) picture();
        const bool done = video_.finish();
        log_line("Aufnahme: %d Bilder, %s", int(video_.frames()), done ? "Datei fertig" : video_.error().c_str());
    }

private:
    void picture() {
        if (LevelPlay* level = session_.level()) level->ease_camera(1000 / kRecordFps);
        session_.draw(screen_);
        if (font_) {
            line(caption_, 0);
            line(step_, 1);
        }
        std::vector<int16_t> sound(video_.samples_due() * 2);
        sink_.render(sound.data(), sound.size() / 2);
        const size_t bytes = size_t(screen_.width()) * size_t(screen_.height()) * 4;
        if (!video_.frame(screen_.pixels(), bytes, sound.data()))
            throw std::runtime_error("Aufnahme: " + video_.error());
    }
    // Rechtsbündig oben, Zeile für Zeile.
    void line(const std::string& text, int row) {
        if (text.empty()) return;
        const int w = font_->text_width(text) + 8, h = font_->height() + 6;
        screen_.fill_rect(screen_.width() - w, row * h, w, h, 0x00101010u);
        font_->draw(screen_, screen_.width() - w + 4, row * h + 3, text, kCaptionColor);
    }

    Session& session_;
    RecordSink& sink_;
    const BitmapFont* font_;
    Surface screen_;
    re::VideoRecorder video_;
    std::string caption_, step_;
    const double span_;
    double due_ = 0;
};

// Außenmaß der Kachel: aus -showcase-window, sonst das Fenster, in dem das Bild genau -res groß ist.
re::Rect tile_of(const Options& opt) {
    if (!opt.showcase_window.empty()) {
        const std::optional<ShowcaseTile> given = parse_showcase_tile(opt.showcase_window);
        if (!given) throw std::runtime_error("-showcase-window: x,y,b,h erwartet");
        return {given->x, given->y, given->x + given->w, given->y + given->h};
    }
    RECT rc = {0, 0, opt.width, opt.height};
#ifdef _WIN32
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
#endif
    constexpr int kCorner = 80;
    const int width = rc.right - rc.left, height = rc.bottom - rc.top;
    return {kCorner, kCorner, kCorner + width, kCorner + height};
}

std::unique_ptr<BitmapFont> load_caption_font(const Options& opt) {
    try {
        return std::make_unique<BitmapFont>(BitmapFont::load(path_join(opt.data_dir, "TINY.FNT")));
    } catch (const std::exception&) {
        log_line("Schaufenster: TINY.FNT fehlt, keine Einblendung");
        return nullptr;
    }
}

// Die Kampagne vom Vorspann bis zum Abspann, Level für Level nach den Routen neben der Exe.
class Campaign {
public:
    Campaign(Session& session, Viewer& screen)
        : session_(session),
          screen_(screen),
          player_(session, [&screen](Session& s) { return screen.frame(s); }),
          routes_(path_join(resource_directory(), "routes")) {
        player_.set_on_order([&screen](size_t number, size_t count, const std::string& line) {
            screen.set_step("Step " + std::to_string(number) + "/" + std::to_string(count) + ": " +
                            line.substr(0, line.find('#')));
        });
    }

    void show_intro(bool on) { intro_ = on; }  // Video ohne Vorspann, außer mit -intro (HANDBUCH.md Abschnitt 42)
    // Teilstrecke (-autopilot-from/-to): erstes und letztes Level; der Abspann läuft nur bis Level 32.
    void set_range(int from, int to) {
        from_ = from;
        to_ = to;
    }

    // Lief bis zum Schlussbild, false bei Esc oder Schließen.
    bool play() {
        try {
            // Titelbilder und Vorspann laufen im Zeitraffer durch (kShowcaseFilmSpeed), erst dann beginnt das Spielen.
            screen_.set_caption("Intro");
            if (intro_ && from_ == 0) session_.play_movies({"LOGO", "INTRO"});
            while (session_.movie()) player_.frames(kStepMs);
            for (int i = from_; i <= to_; ++i) play_level(i);
            // Abspann nach Level 32.
            for (int t = 0; session_.movie() && t < 20 * 60 * 1000; t += kStepMs) player_.frames(kStepMs);
            screen_.finish(showcase_end_caption(won_, total(), helps_));
            return true;
        } catch (const playthrough::Aborted&) {
            return false;
        }
    }
    int won() const { return won_; }
    int total() const { return to_ - from_ + 1; }
    int helps() const { return helps_; }

private:
    bool intro_ = true;  // Logo und Vorspann zeigen
    int from_ = 0, to_ = kLevels - 1;
    static std::string label_of(int i) {
        const std::string name = i < 4 ? "Training " + std::to_string(i + 1) : "Level " + std::to_string(i - 3);
        return name + " (" + std::to_string(i + 1) + "/" + std::to_string(kLevels) + ")";
    }
    void caption(const std::string& label, const std::string& note) {
        screen_.set_caption(label + note + ", helps: " + std::to_string(helps_));
    }
    // Weiter über die Menüs, wenn das Spiel das Level anbietet; sonst direkt (das zählt als Hilfe).
    bool start(int i, const std::string& label) {
        if (!session_.level() && player_.menu_to_level(i)) return true;
        session_.start_level(playthrough::level_file(i));
        ++helps_;
        caption(label, "");
        return session_.level() != nullptr;
    }
    void play_level(int i) {
        const std::string label = label_of(i);
        const std::vector<std::string> route = playthrough::read_lines(path_join(routes_, playthrough::route_file(i)));
        if (route.empty()) {
            caption(label, ": no route yet, skipped");
            player_.frames(1500);
            return;
        }
        caption(label, "");
        std::string why;
        if (start(i, label) && player_.play_level(i, route, playthrough::CampaignPlayer::SaveCheck::Skip, why)) {
            ++won_;
            return;
        }
        log_line("Schaufenster: %s nicht gewonnen: %s", label.c_str(), why.c_str());
        caption(label, ": not won");
        player_.frames(1500);
        player_.leave_level();
    }

    Session& session_;
    Viewer& screen_;
    playthrough::CampaignPlayer player_;
    std::string routes_;
    int won_ = 0, helps_ = 0;
};

// -autopilot-from und -autopilot-to: leer heißt Anfang bzw. Ende der Kampagne.
void apply_range(Campaign& campaign, const Options& opt) {
    const auto index = [](const std::string& name, int fallback, const char* option) {
        if (name.empty()) return fallback;
        const int i = playthrough::level_index(name);
        if (i < 0) throw std::runtime_error(std::string(option) + ": T1 bis T4 oder 1 bis 32 erwartet, nicht " + name);
        return i;
    };
    const int from = index(opt.autopilot_from, 0, "-autopilot-from"),
              to = index(opt.autopilot_to, kLevels - 1, "-autopilot-to");
    if (from > to) throw std::runtime_error("-autopilot-from liegt hinter -autopilot-to");
    campaign.set_range(from, to);
}

// What the session plays into: the device or recording itself, or with -showcase-nomusic the filter before it.
SoundSink* session_sink(const Options& opt, SoundSink* out, std::optional<NoMusicSink>& filter) {
    if (!opt.showcase_nomusic || !out) return out;
    log_line("Showcase: no music (-showcase-nomusic)");
    return &filter.emplace(*out);
}

int record_showcase(const Options& opt, const GameData& data) {
    const ViewFit fit = record_view(opt);
    RecordSink sink(data);
    std::optional<NoMusicSink> no_music;
    Session session(data, fit.view_w, fit.view_h, session_sink(opt, &sink, no_music));
    session.set_menu_allowed(false);
    session.set_blur_borders(opt.blur_borders);
    session.set_progress_file(std::string());
    const std::unique_ptr<BitmapFont> font = load_caption_font(opt);
    Film film(opt, session, sink, font.get());
    Campaign campaign(session, film);
    campaign.show_intro(opt.skip_intro == 0);
    apply_range(campaign, opt);
    campaign.play();
    log_line("Aufnahme: %d von %d Leveln, Hilfen: %d", campaign.won(), campaign.total(), campaign.helps());
    return 0;
}

}  // namespace

int run_showcase(const Options& opt, const GameData& data) {
    if (!opt.record_path.empty()) return record_showcase(opt, data);
#ifdef _WIN32
    timeBeginPeriod(1);  // schnelle Uhr für Sleep(1) und die Pausen zwischen den Bildern
#endif
    Window window("Gruntz (re-gruntz) Autopilot", opt.width, opt.height, tile_of(opt));
    window.set_escape_closes(false);
    std::unique_ptr<DeviceSink> sink;
    if (opt.showcase_sound && opt.showcase_speed == 1) sink = std::make_unique<DeviceSink>(data);
    std::optional<NoMusicSink> no_music;
    Session session(data, opt.width, opt.height, session_sink(opt, sink.get(), no_music));
    session.set_menu_allowed(false);
    session.set_blur_borders(opt.blur_borders);
    session.set_progress_file(
        std::string());  // Fortschritt nur im Speicher: wie ein neues Spiel, nichts auf der Platte
    const std::unique_ptr<BitmapFont> font = load_caption_font(opt);
    Screen screen(opt, window, session, font.get());
    Campaign campaign(session, screen);
    apply_range(campaign, opt);
    if (!campaign.play()) log_line("Schaufenster: abgebrochen (Esc oder Fenster geschlossen)");
    log_line("Schaufenster: %d von %d Leveln, Hilfen: %d", campaign.won(), campaign.total(), campaign.helps());
#ifdef _WIN32
    timeEndPeriod(1);
#endif
    return 0;
}

}  // namespace gruntz
