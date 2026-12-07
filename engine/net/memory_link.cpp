#include "net/memory_link.h"

#include <utility>

namespace gruntz::net {

namespace {

struct Pipe {
    std::deque<Bytes> queue;
    bool closed = false;
};

class MemoryLink : public Link {
public:
    MemoryLink(std::shared_ptr<Pipe> in, std::shared_ptr<Pipe> out) : in_(std::move(in)), out_(std::move(out)) {}
    ~MemoryLink() override { MemoryLink::close(); }
    MemoryLink(const MemoryLink&) = delete;
    MemoryLink& operator=(const MemoryLink&) = delete;

    bool send(const Bytes& message) override {
        if (in_->closed || out_->closed || message.empty() || message.size() > kMaxMessage) return false;
        out_->queue.push_back(message);
        return true;
    }
    bool receive(Bytes& message) override {
        if (in_->queue.empty()) return false;
        message = std::move(in_->queue.front());
        in_->queue.pop_front();
        return true;
    }
    bool open() const override { return !in_->queue.empty() || (!in_->closed && !out_->closed); }
    void close() override {
        in_->closed = true;
        out_->closed = true;
        in_->queue.clear();  // wer schließt, liest nicht mehr; das Gegenüber liest seinen Rest noch
    }

private:
    std::shared_ptr<Pipe> in_, out_;
};

}  // namespace

LinkPair memory_pair() {
    auto ab = std::make_shared<Pipe>();
    auto ba = std::make_shared<Pipe>();
    LinkPair p;
    p.a = std::make_unique<MemoryLink>(ba, ab);
    p.b = std::make_unique<MemoryLink>(ab, ba);
    return p;
}

std::unique_ptr<Link> MemoryAcceptor::connect() {
    LinkPair p = memory_pair();
    waiting_.push_back(std::move(p.a));
    return std::move(p.b);
}

std::unique_ptr<Link> MemoryAcceptor::accept() {
    if (waiting_.empty()) return nullptr;
    std::unique_ptr<Link> l = std::move(waiting_.front());
    waiting_.pop_front();
    return l;
}

}  // namespace gruntz::net
