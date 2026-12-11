#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace hum::dsl
{
    class SourceManager;

    /// A source identifier scoped to the manager that issued it.
    class SourceId
    {
    public:
        bool operator==(const SourceId&) const = default;

    private:
        friend class SourceManager;
        explicit SourceId(std::size_t index) : index_(index) {}
        std::size_t index_;
    };

    struct SourceSpan
    {
        SourceId source;
        std::size_t start;
        std::size_t end;

        bool operator==(const SourceSpan&) const = default;
    };

    struct SourceLocation
    {
        std::size_t line;
        std::size_t column;

        bool operator==(const SourceLocation&) const = default;
    };

    /// Owns immutable source bytes. Views stay valid until the manager is destroyed.
    class SourceManager
    {
    public:
        SourceManager() = default;
        SourceManager(const SourceManager&) = delete;
        SourceManager& operator=(const SourceManager&) = delete;

        SourceId add_source(std::string name, std::string bytes);
        std::string_view name(SourceId source) const;
        std::string_view bytes(SourceId source) const;
        std::string_view slice(SourceSpan span) const;
        SourceLocation location(SourceId source, std::size_t offset) const;

    private:
        struct Source
        {
            std::string name;
            std::string bytes;
            std::vector<std::size_t> line_starts;
        };

        std::deque<Source> sources_;
    };
}
