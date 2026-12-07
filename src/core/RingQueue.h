#pragma once
#include <stddef.h>
#include <stdint.h>

namespace kb {

// Fixed-size FIFO of bytes. Not thread-safe: callers serialize access.
template <size_t N>
class RingQueue {
public:
    bool push(uint8_t v) {
        if (count_ == N) return false;
        buf_[(head_ + count_) % N] = v;
        ++count_;
        return true;
    }
    bool pop(uint8_t& out) {
        if (count_ == 0) return false;
        out = buf_[head_];
        head_ = (head_ + 1) % N;
        --count_;
        return true;
    }
    void clear() { head_ = 0; count_ = 0; }
    size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    static constexpr size_t capacity() { return N; }

private:
    uint8_t buf_[N] = {};
    size_t head_ = 0;
    size_t count_ = 0;
};

}  // namespace kb
