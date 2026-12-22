#pragma once

// KESTREL_DEFER runs a block when the enclosing scope ends, however it ends: at its closing brace,
// at a return, or when an exception passes through. It is `defer` from Odin and Go.
//
//     SDL_Window* window = SDL_CreateWindow(...);
//     KESTREL_DEFER { SDL_DestroyWindow(window); };
//
// Write it on the line after acquiring something, so that the release is seen beside the
// acquisition. Several in one scope run in reverse order, the last one first. The block may use
// the variables around it; it runs while they are all still alive.
//
// It belongs to the scope, as in Odin: a KESTREL_DEFER inside a loop or an if runs when that
// block ends, not when the function returns as Go's defer does.
//
// The block must not throw. It can run while another exception is passing through, and a second
// exception then ends the program.

namespace kestrel {

// Holds the block and runs it from its destructor. Use the macro; this is how it works.
template <typename Block>
class Deferred {
public:
    Deferred(Block block) : block_(block) {}
    ~Deferred() {
        block_();
    }

    Deferred(const Deferred&) = delete;
    Deferred& operator=(const Deferred&) = delete;

private:
    Block block_;
};

} // namespace kestrel

// Each use needs a variable with a name of its own; the line number supplies it.
#define KESTREL_DEFER_JOIN_AGAIN(left, right) left##right
#define KESTREL_DEFER_JOIN(left, right) KESTREL_DEFER_JOIN_AGAIN(left, right)
#define KESTREL_DEFER const ::kestrel::Deferred KESTREL_DEFER_JOIN(deferred_at_line_, __LINE__) = [&]()
