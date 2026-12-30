#include "flow/level_play.h"

#include <algorithm>
#include <cmath>

#include "assets/rez_archive.h"
#include "audio/sound_table.h"
#include "core/log.h"

namespace gruntz {

namespace {
constexpr int kPassStartMs = 100;  // longer than one step of the game, shorter than any pass with a sound
}  // namespace

void sound_position(int x, int y, int cam_x, int cam_y, int view_w, int view_h, float& volume, float& pan) {
    const int sx = x - cam_x, sy = y - cam_y;
    const float fade_x = (std::max)(1.0f, float(view_w) * 0.5f), fade_y = (std::max)(1.0f, float(view_h) * 0.5f);
    float out_x = 0, out_y = 0;
    if (sx < 0)
        out_x = float(-sx);
    else if (sx >= view_w)
        out_x = float(sx - view_w + 1);
    if (sy < 0)
        out_y = float(-sy);
    else if (sy >= view_h)
        out_y = float(sy - view_h + 1);
    volume = (std::max)(0.0f, 1.0f - (std::max)(out_x / fade_x, out_y / fade_y));
    const float half = (std::max)(1.0f, float(view_w) * 0.5f);
    pan = (std::max)(-0.7f, (std::min)(0.7f, (float(sx) - half) / half * 0.7f));
}

float ambient_rect_volume(float base, const WwdRect& rect, int mid_x, int mid_y) {
    if (rect.right <= rect.left || rect.bottom <= rect.top) return (std::min)(1.0f, base);
    const float x = float(mid_x - rect.left) / float(rect.right - rect.left);
    const float y = float(mid_y - rect.top) / float(rect.bottom - rect.top);
    const float dx = (std::max)(0.0f, x > 0.5f ? 1.0f - x : x) * 2.0f;
    const float dy = (std::max)(0.0f, y > 0.5f ? 1.0f - y : y) * 2.0f;
    const float offset = std::sqrt((std::min)(dx, dy)) + (base > 1.0f ? base - 1.0f : 0.0f);
    return (std::min)(1.0f, base * offset);
}

// Eine Dauerschleife mit Rechteck fordert das Original nur an, solange die Mitte des Spielfelds darin liegt (rechter
// und unterer Rand ausgeschlossen), und stoppt sie beim Verlassen; ohne Rechteck läuft sie immer. Gemessen an den
// Tonanforderungen des laufenden Originals (docs/original-vergleich.md, Karte 3521).
void LevelPlay::update_ambient_loop(Ambient& a, int mid_x, int mid_y) {
    const WwdRect& r = a.rect;
    const bool audible = r.right <= r.left || r.bottom <= r.top ||
                         (mid_x >= r.left && mid_x < r.right && mid_y >= r.top && mid_y < r.bottom);
    const float volume = ambient_rect_volume(a.volume, r, mid_x, mid_y);
    if (audible && !a.on) {
        a.handle = sink_->play(a.path, volume, 0.0f, true);
    } else if (!audible && a.on) {
        if (a.handle) sink_->stop(a.handle);
        a.handle = 0;
    } else if (a.handle) {
        sink_->set_volume(a.handle, volume);
    }
    a.on = audible;
}

// Dauerschleifen (neu) starten und die Pausen der übrigen ab der Levelzeit planen: beim Laden und nach jedem Sprung.
void LevelPlay::start_ambient() {
    for (Ambient& a : ambient_) {
        a.on = false;
        a.handle = 0;
        if (a.loop) {
            if (sink_) update_ambient_loop(a, cam_x() + play_w() / 2, cam_y() + view_h_ / 2);
        } else {
            const int32_t span = (std::max)(0, a.pause_max - a.pause_min);
            a.paused = true;
            a.next_ms = int32_t(game_.time_ms()) + a.pause_min + int32_t(span > 0 ? random() % uint32_t(span + 1) : 0);
        }
    }
}

uint32_t LevelPlay::random() {
    // xorshift32, fester Anfangswert: zwei Läufe mit denselben Eingaben klingen gleich.
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

void LevelPlay::play_at(const std::string& path, int x, int y, uint32_t late_ms) {
    if (!sink_ || path.empty()) return;
    // Derselbe Ton nur einmal je Bild: die Logik meldet z. B. GAUNTLETZGRUNT/USEGAUNTLETSWING selbst, und ITEM.ANI
    // trägt ihn im ersten Bild als Ereignis (belegt im Log); beides käme im selben Schritt.
    std::string key = normalize_rez_path(path);
    if (key.size() < 4 || key.compare(key.size() - 4, 4, ".WAV") != 0) key += ".WAV";
    if (!frame_sounds_.insert(key).second) return;
    float volume = 0, pan = 0;
    sound_position(x, y, screen_left(), cam_y(), view_w_, view_h_, volume, pan);
    if (volume < 0.01f) return;
    if (const uint32_t pause = sound_min_interval_ms(key)) {
        const int64_t due = int64_t(game_.time_ms()) - late_ms;
        const auto last = sound_started_.find(key);
        // A jump back in time (checkpoint) opens the gate again; late_ms alone can only go back by kPassStartMs.
        if (last != sound_started_.end() && due + kPassStartMs >= last->second && due - last->second < pause) return;
        sound_started_[key] = due;
    }
    sink_->play(path, volume, pan, false);
}

const LevelPlay::AniInfo& LevelPlay::ani_info(const std::string& path) {
    auto it = anis_.find(path);
    if (it != anis_.end()) return it->second;
    AniInfo info;
    if (const RezEntry* e = data_.find(path)) {
        try {
            info.anim = Animation::decode(data_.data(*e));
            info.timing = frame_timings(info.anim);
            info.ok = !info.timing.empty();
        } catch (const std::exception& ex) {
            log_line("ANI %s unlesbar: %s", path.c_str(), ex.what());
        }
    }
    return anis_.emplace(path, std::move(info)).first->second;
}

void LevelPlay::grunt_animation_sounds() {
    // Töne aus den ANI-Ereignissen (Schritte, Werkzeug, Augenzwinkern), belegt in docs/module-audio.md: beim Wechsel
    // auf ein Bild mit Ereignis einen der genannten Töne abspielen (mehrere Namen: zufällig einer, vermutet).
    for (const GruntPose& p : poses_) {
        const GruntRenderer::Resolved& r = view_->grunts().resolve(p);
        if (!r.clip) continue;
        const AniInfo& info = ani_info(r.ani);
        if (!info.ok) continue;
        const int frame = frame_at_time(info.timing, p.action_time_ms, r.mode);
        GruntSound& gs = grunt_sounds_[p.id];
        if (gs.ani != r.ani) {
            gs.ani = r.ani;
            gs.frame = -1;
        }
        if (frame == gs.frame) continue;
        gs.frame = frame;
        if (frame < 0 || size_t(frame) >= info.anim.frames.size()) continue;
        const std::string& event = info.anim.frames[size_t(frame)].event;
        if (event.empty()) continue;
        const std::vector<std::string> sounds = animation_event_sounds(event, area_);
        if (sounds.empty()) continue;
        ++animation_sounds_;
        if (logged_events_.insert(r.ani + "|" + event).second)
            log_line("ANI-Ereignis %s Bild %d: %s", r.ani.c_str(), frame, event.c_str());
        play_at(sounds[random() % sounds.size()], p.x, p.y);
    }
}

void LevelPlay::object_animation_sounds() {
    // Wie bei den Grunts: Ereignis im Bild der ANI eines Levelobjekts oder Effekts (Fackeln, Fallen, Felsbruch ...)
    // spielt seinen Ton; nur für Objekte im Bild und eine Kachel darum (play_at dämpft nach Abstand).
    const int m = 2 * Game::kTileSize;
    for (const LevelView::AnimatedObject& o :
         view_->animated_in(screen_left() - m, cam_y() - m, screen_left() + view_w_ + m, cam_y() + view_h_ + m,
                            int32_t(game_.time_ms()))) {
        const AniInfo& info = ani_info(o.ani);
        if (!info.ok) continue;
        const int frame = frame_at_time(info.timing, o.local_ms, o.mode);
        // The pass counts too: an ANI with a single picture asks again with every pass (RAINCLOUD.ANI every 5 s), and
        // only at its start, so an object that comes into view in between is silent until the next one.
        const int total = (std::max)(1, total_duration_ms(info.timing));
        const int pass = o.mode == PlayMode::Loop ? o.local_ms / total : 0;
        if (o.mode == PlayMode::Loop && info.timing.size() == 1 && o.local_ms % total >= kPassStartMs) continue;
        SeenFrame& seen = object_frames_[o.key];
        if (seen.ani != o.ani) seen = {o.ani, -1, 0};
        if (frame == seen.frame && pass == seen.pass) continue;
        seen.frame = frame;
        seen.pass = pass;
        if (frame < 0 || size_t(frame) >= info.anim.frames.size()) continue;
        const std::string& event = info.anim.frames[size_t(frame)].event;
        if (event.empty()) continue;
        const std::vector<std::string> sounds = animation_event_sounds(event, area_);
        if (sounds.empty()) continue;
        ++animation_sounds_;
        ++object_sounds_;
        if (logged_events_.insert(o.ani + "|" + event).second)
            log_line("ANI-Ereignis %s Bild %d: %s", o.ani.c_str(), frame, event.c_str());
        // Counted from the start of the pass: PLANEHAZARDFLY has a pass and an interval of 5 s, so the uneven length of
        // the frames would drop every other start.
        const int late = info.timing.size() == 1 && o.mode == PlayMode::Loop ? o.local_ms % total : 0;
        play_at(sounds[random() % sounds.size()], o.x, o.y, uint32_t(late));
    }
}

void LevelPlay::update_ambient() {
    if (!sink_) return;
    const int mid_x = cam_x() + play_w() / 2, mid_y = cam_y() + view_h_ / 2;  // Mitte des Spielfelds
    const int32_t now = int32_t(game_.time_ms());
    for (Ambient& a : ambient_) {
        if (a.loop) {
            update_ambient_loop(a, mid_x, mid_y);
            continue;
        }
        const float volume = ambient_rect_volume(a.volume, a.rect, mid_x, mid_y);
        if (now < a.next_ms) continue;
        if (a.paused) {
            // SoundView: beim Fortsetzen einmal abspielen, dann nach der Spielzeit wieder Pause.
            if (volume >= 0.01f) sink_->play(a.path, volume, 0.0f, false);
            a.paused = false;
            const int32_t span = (std::max)(0, a.play_max - a.play_min);
            a.next_ms = now + a.play_min + int32_t(span > 0 ? random() % uint32_t(span + 1) : 0);
        } else {
            a.paused = true;
            const int32_t span = (std::max)(0, a.pause_max - a.pause_min);
            a.next_ms = now + (std::max)(1, a.pause_min + int32_t(span > 0 ? random() % uint32_t(span + 1) : 0));
        }
    }
}

}  // namespace gruntz

