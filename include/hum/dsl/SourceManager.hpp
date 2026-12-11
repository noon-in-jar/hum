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

    /// Half-open range of bytes in one registered source.
    struct SourceSpan
    {
        /// Identifier of the source containing the range.
        SourceId source;
        /// Inclusive byte offset from the beginning of the source.
        std::size_t start;
        /// Exclusive byte offset from the beginning of the source.
        std::size_t end;

        bool operator==(const SourceSpan&) const = default;
    };

    /// One-based line and column in a registered source.
    struct SourceLocation
    {
        /// Line number, starting at one.
        std::size_t line;
        /// Column measured in Unicode scalars, starting at one.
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

        /// Register an immutable source buffer.
        /// @param name Display name for the source.
        /// @param bytes Original source bytes.
        /// @return Identifier scoped to this manager.
        SourceId add_source(std::string name, std::string bytes);
        /// Get the display name for a registered source.
        /// @param source Identifier issued by this manager.
        /// @return View of the stored display name.
        std::string_view name(SourceId source) const;
        /// Get the entire registered source buffer.
        /// @param source Identifier issued by this manager.
        /// @return View of the stored source bytes.
        std::string_view bytes(SourceId source) const;
        /// Get a byte range from a registered source.
        /// @param span Range in a source registered with this manager.
        /// @return View of the original bytes in that range.
        /// @throws std::out_of_range If the range is reversed or extends beyond EOF.
        std::string_view slice(SourceSpan span) const;
        /// Map a byte offset to a one-based line and column.
        /// @param source Identifier issued by this manager.
        /// @param offset Byte offset, which may point at EOF.
        /// @return Location of the offset in the source.
        /// @throws std::out_of_range If the offset is beyond EOF.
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
