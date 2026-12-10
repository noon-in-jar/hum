#include "AllocationProbe.hpp"

#include <cstdlib>
#include <new>

#ifdef _WIN32
#include <malloc.h>
#endif

namespace
{
    thread_local hum::test::AllocationProbe* active_probe = nullptr;

    [[nodiscard]] void* try_allocate(std::size_t size, std::size_t alignment = 0) noexcept
    {
        if (active_probe)
            ++active_probe->allocations;
        if (size == 0)
            size = 1;

        void* pointer = nullptr;
        if (alignment == 0)
            pointer = std::malloc(size);
        else
        {
#ifdef _WIN32
            pointer = _aligned_malloc(size, alignment);
#else
            if (posix_memalign(&pointer, alignment, size) != 0)
                pointer = nullptr;
#endif
        }

        return pointer;
    }

    [[nodiscard]] void* allocate(std::size_t size, std::size_t alignment = 0)
    {
        if (auto* pointer = try_allocate(size, alignment))
            return pointer;
        throw std::bad_alloc();
    }

    void deallocate(void* pointer, bool aligned = false) noexcept
    {
        if (pointer && active_probe)
            ++active_probe->deallocations;
#ifdef _WIN32
        if (aligned)
        {
            _aligned_free(pointer);
            return;
        }
#else
        static_cast<void>(aligned);
#endif
        std::free(pointer);
    }
}

namespace hum::test
{
    AllocationProbe::AllocationProbe() noexcept : previous_(active_probe) { active_probe = this; }
    AllocationProbe::~AllocationProbe() noexcept { active_probe = previous_; }
}

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void* operator new(std::size_t size, std::align_val_t align)
{
    return allocate(size, static_cast<std::size_t>(align));
}
void* operator new[](std::size_t size, std::align_val_t align)
{
    return allocate(size, static_cast<std::size_t>(align));
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return try_allocate(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return try_allocate(size); }
void* operator new(std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept
{
    return try_allocate(size, static_cast<std::size_t>(align));
}
void* operator new[](std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept
{
    return try_allocate(size, static_cast<std::size_t>(align));
}

void operator delete(void* pointer) noexcept { deallocate(pointer); }
void operator delete[](void* pointer) noexcept { deallocate(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { deallocate(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { deallocate(pointer); }
void operator delete(void* pointer, std::align_val_t) noexcept { deallocate(pointer, true); }
void operator delete[](void* pointer, std::align_val_t) noexcept { deallocate(pointer, true); }
void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept { deallocate(pointer, true); }
void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept { deallocate(pointer, true); }
void operator delete(void* pointer, const std::nothrow_t&) noexcept { deallocate(pointer); }
void operator delete[](void* pointer, const std::nothrow_t&) noexcept { deallocate(pointer); }
void operator delete(void* pointer, std::align_val_t, const std::nothrow_t&) noexcept { deallocate(pointer, true); }
void operator delete[](void* pointer, std::align_val_t, const std::nothrow_t&) noexcept { deallocate(pointer, true); }
