#include "net/host_lookup.h"

#include <system_error>
#include <thread>

#include "net/udp.h"

namespace gruntz::net {

HostLookup::HostLookup(const std::string& name) : answer_(std::make_shared<Answer>()) {
    try {
        std::thread([answer = answer_, name] {
            answer->ip = look_up_host(name);
            answer->done = true;
        }).detach();
    } catch (const std::system_error&) {
        answer_->done = true;  // no thread, no address
    }
}

}  // namespace gruntz::net
