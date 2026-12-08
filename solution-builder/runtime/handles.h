// Owning pointers for C library objects.
//
// Handle<VdoStream, g_object_unref> holds a VdoStream* and calls
// g_object_unref() on it when the Handle goes away, even when an exception
// leaves the function early. Objects are released in the reverse order they
// were made, which is the order the libraries expect.
#pragma once

#include <memory>

template <auto Free>
struct FreeWith {
    template <class T>
    void operator()(T* p) const noexcept {
        if (p) {
            Free(p);
        }
    }
};

template <class T, auto Free>
using Handle = std::unique_ptr<T, FreeWith<Free>>;
