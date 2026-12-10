#pragma once

#include <cstddef>

namespace hum::test
{
    // Tracks C++ allocations and deallocations on the current thread only.
    class AllocationProbe
    {
    public:
        AllocationProbe() noexcept;
        ~AllocationProbe() noexcept;
        AllocationProbe(const AllocationProbe&) = delete;
        AllocationProbe& operator=(const AllocationProbe&) = delete;

        std::size_t allocations = 0;
        std::size_t deallocations = 0;

    private:
        AllocationProbe* previous_;
    };
}
