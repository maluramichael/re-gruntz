#pragma once
// Host and guest of a network game in one process, for the tests of the session.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "os_compat.h"

namespace gruntz::test {

inline bool click(Session& s, const std::string& id) {
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = id;
    SessionInput in;
    if (!s.locate(st, in.pointer.x, in.pointer.y)) return false;
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    return true;
}

struct Two {
    explicit Two(const std::string& dir, SoundSink* guest_sink = nullptr)
        : data(dir), host(data, 640, 480, nullptr), guest(data, 640, 480, guest_sink) {
        const bool loopback = true;
        host.set_net("Ann", 0, loopback);
        guest.set_net("Bob", 0, loopback);
    }
    GameData data;
    Session host, guest;
    bool sockets = false;

    void step(int ms = 20) {
        const SessionInput idle;
        host.update(ms, idle);
        guest.update(ms, idle);
        if (sockets) Sleep(0);
    }
    template <class F>
    bool until(F done, int ms = 20, int rounds = 4000) {
        for (int i = 0; i < rounds; ++i) {
            if (done()) return true;
            step(ms);
            if (sockets && i > 100) Sleep(1);
        }
        return done();
    }
    bool in_lobby() {
        return until([&] { return guest.match() && guest.match()->phase() == net::Phase::Lobby; });
    }
    bool playing() {
        return until([&] {
            return host.level() && guest.level() && host.match() && guest.match() && host.match()->turns_done() > 2 &&
                   guest.match()->turns_done() > 2;
        });
    }
    // Beide auf dieselbe Spielzeit bringen und die Prüfsummen vergleichen.
    bool same_state() {
        const SessionInput idle;
        for (int i = 0; i < 2000; ++i) {
            if (!host.level() || !guest.level()) return false;
            const uint32_t a = host.level()->game().time_ms(), b = guest.level()->game().time_ms();
            if (a == b) return host.level()->game().checksum() == guest.level()->game().checksum();
            (a < b ? host : guest).update(10, idle);
            if (sockets) Sleep(1);
        }
        return false;
    }
};

inline void shot(Session& s, const char* name) {
    const char* dir = std::getenv("GRUNTZ_SHOT_DIR");
    if (!dir) return;
    Surface screen(640, 480);
    s.draw(screen);
    screen.save_bmp(std::string(dir) + "/" + name);
}

// A Custom folder of one player, empty at the start and removed again.
class CustomFolder {
public:
    explicit CustomFolder(const std::string& name) {
        const char* const temp = std::getenv("TEMP");
        dir_ = path_join(temp ? temp : ".", name);
        make_directory(dir_);
        clear();
    }
    ~CustomFolder() { clear(); }
    CustomFolder(const CustomFolder&) = delete;
    CustomFolder& operator=(const CustomFolder&) = delete;
    CustomFolder(CustomFolder&&) = delete;
    CustomFolder& operator=(CustomFolder&&) = delete;

    const std::string& dir() const { return dir_; }
    void put(const std::string& name, const std::vector<uint8_t>& bytes) const {
        write_file(path_join(dir_, name), bytes);
    }
    void clear() const {
        for (const std::string& name : list_files(dir_, "*")) std::remove(path_join(dir_, name).c_str());
    }

private:
    std::string dir_;
};

}  // namespace gruntz::test
