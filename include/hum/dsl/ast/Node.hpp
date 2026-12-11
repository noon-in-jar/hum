#pragma once

#include <hum/dsl/SourceManager.hpp>

#include <memory>

namespace hum::dsl::ast
{
    /// Common base of all source-spanned syntax nodes.
    struct Node
    {
        /// Half-open byte range covering the node.
        SourceSpan span;
        /// Destroy a node through its base pointer.
        virtual ~Node() = default;

        /// Initialize the common source range.
        /// @param source_span Half-open byte range covering the node.
        Node(SourceSpan source_span) : span(source_span) {}
    };

    /// Base of all expression nodes.
    struct Expression : Node
    {
        /// Initialize the source range and computed tree depth.
        /// @param source_span Half-open byte range covering the expression.
        /// @param tree_depth Number of expression nodes on the longest path to a leaf.
        Expression(SourceSpan source_span, std::size_t tree_depth)
            : Node(source_span), depth(tree_depth) {}

        /// Number of expression nodes on the longest path to a leaf.
        const std::size_t depth;
    };

    /// Base of nodes that can appear in the program's statement list.
    struct Statement : Node
    {
        /// Initialize the source range of a statement.
        /// @param source_span Half-open byte range covering the statement.
        Statement(SourceSpan source_span) : Node(source_span) {}
    };

    /// Base of sequence events and repeat blocks.
    struct SequenceItem : Node
    {
        /// Initialize the source range of a sequence item.
        /// @param source_span Half-open byte range covering the item.
        SequenceItem(SourceSpan source_span) : Node(source_span) {}
    };

    /// Owning pointer to an expression node.
    using Expr = std::unique_ptr<Expression>;
}
