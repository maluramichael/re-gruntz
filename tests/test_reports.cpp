// One case for every kind of report a player wrote about one of the game rebuilds. A report about one game counts for
// all of them, so the names start with report_ everywhere. Made-up files only: no game data, no window, no sound device.
#include <memory>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "audio/clip_cache.h"
#include "audio/mixer.h"
#include "check.h"
#include "core/file.h"
#include "core/log.h"
#include "made_up_files.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::made_up_archive;

namespace {

// An empty spot below the temp folder of the run for one case.
std::string report_folder(const char* name) {
    const char* temp = std::getenv("TEMP");
    const std::string folder = path_join(temp ? temp : ".", name);
    make_directory(folder);
    return folder;
}

// A game folder with a GRUNTZ.REZ and nothing else.
std::string folder_with_archive(const char* name) {
    const std::string folder = report_folder(name);
    write_file(path_join(folder, "GRUNTZ.REZ"), made_up_archive());
    return folder;
}

size_t count_in(const std::string& text, const std::string& word) {
    size_t count = 0;
    for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + word.size())) ++count;
    return count;
}

}  // namespace

// Some editions come without the patch 1.01 and without the voices.
GRUNTZ_TEST(report_other_edition_no_patch_no_voices) {
    const std::string folder = folder_with_archive("report-no-patch");
    const std::string log_path = path_join(folder, "gruntz.log");
    log_open(log_path);
    const GameData data(folder);
    check(data.find("AREA1/001.PID") != nullptr && !data.patch() && !data.voices(), "GRUNTZ.REZ alone opens");

    ClipCache clips(data);
    Mixer mixer;
    for (int i = 0; i < 2; ++i)
        check(mixer.play(clips.get("VOICES/ACKNOWLEDGE/SELECTGRUNT1A"), 1.0f, false, 0.0f) == 0,
              "a voice that is not there is not played");

    const std::vector<uint8_t> bytes = read_file(log_path);
    const std::string log(bytes.begin(), bytes.end());
    for (const char* missing : {"GRUNTZ.ZZZ", "GRUNTZ.VRZ", "VOICES/ACKNOWLEDGE/SELECTGRUNT1A.WAV"})
        check(count_in(log, missing) == 1, std::string("the log names ") + missing + " once");
}

GRUNTZ_TEST(report_other_edition_missing_archive) {
    const std::string folder = report_folder("report-no-archive");
    std::string error;
    try {
        const GameData data(folder);
    } catch (const std::exception& ex) {
        error = ex.what();
    }
    check(count_in(error, "GRUNTZ.REZ") == 1 && count_in(error, folder) == 1, "the error names the file: " + error);
    check(count_in(error, "launcher") == 1 && count_in(error, "-data") == 1, "and says what to do: " + error);
}
