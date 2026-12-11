#include <hum/dsl/SourceManager.hpp>

#include "Utf8.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace hum::dsl
{
    SourceId SourceManager::add_source(std::string name, std::string bytes)
    {
        std::vector<std::size_t> line_starts{0};
        for (std::size_t offset = 0; offset < bytes.size(); ++offset)
        {
            if (!detail::line_break(bytes[offset]))
                continue;
            if (bytes[offset] == '\r' && offset + 1 < bytes.size() && bytes[offset + 1] == '\n')
                ++offset;
            line_starts.push_back(offset + 1);
        }

        const SourceId id{sources_.size()};
        sources_.push_back({std::move(name), std::move(bytes), std::move(line_starts)});
        return id;
    }

    std::string_view SourceManager::name(SourceId source) const
    {
        return sources_.at(source.index_).name;
    }

    std::string_view SourceManager::bytes(SourceId source) const
    {
        return sources_.at(source.index_).bytes;
    }

    std::string_view SourceManager::slice(SourceSpan span) const
    {
        const auto input = bytes(span.source);
        if (span.start > span.end || span.end > input.size())
            throw std::out_of_range("invalid source span");
        return input.substr(span.start, span.end - span.start);
    }

    SourceLocation SourceManager::location(SourceId source, std::size_t offset) const
    {
        const auto& entry = sources_.at(source.index_);
        const std::string_view input = entry.bytes;
        if (offset > input.size())
            throw std::out_of_range("source offset beyond EOF");

        const auto next_line = std::upper_bound(entry.line_starts.begin(), entry.line_starts.end(), offset);
        std::size_t column = 1;
        for (auto cursor = *(next_line - 1); cursor < offset; ++column)
        {
            const auto width = std::max(std::size_t{1}, detail::utf8_width(input.substr(cursor)));
            if (width > offset - cursor)
                break;
            cursor += width;
        }
        return {static_cast<std::size_t>(next_line - entry.line_starts.begin()), column};
    }
}
