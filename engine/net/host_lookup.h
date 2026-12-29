#pragma once
// Address of a host name, asked in a thread of its own because the system may take seconds for it.
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace gruntz::net {

class HostLookup {
public:
    explicit HostLookup(const std::string& name);
    bool done() const { return answer_->done; }
    // IPv4 in host byte order, empty while it is not done or if there is no such host.
    std::optional<uint32_t> ip() const { return done() ? answer_->ip : std::nullopt; }

private:
    struct Answer {
        std::atomic<bool> done{false};
        std::optional<uint32_t> ip;  // written before done
    };
    std::shared_ptr<Answer> answer_;  // shared with the thread, which may outlive this
};

}  // namespace gruntz::net
