#include "semantic_tokens.h"
#include "protocol/positions.h"
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace lbx::lsp {
namespace {
enum TokenType : ::lsp::Uint { Type, Property, String, Comment, Operator, Keyword };

std::optional<TokenType> tokenType(std::string_view kind) {
    if (kind == "component") return Type;
    if (kind == "attribute") return Property;
    if (kind == "string" || kind == "text") return String;
    if (kind == "comment") return Comment;
    if (kind == "punctuation") return Operator;
    if (kind == "style" || kind == "scopedStyle" || kind == "name") return Keyword;
    // Native C++, whitespace, and recovery errors intentionally remain uncolored.
    return std::nullopt;
}

std::vector<::lsp::Uint> encodeTokens(const ::lbx::SourceFile& source, const std::vector<::lbx::Token>& tokens) {
    std::vector<::lsp::Uint> data;
    ::lsp::Uint lastLine = 0, lastColumn = 0, lastEnd = 0;
    const auto& text = source.text();
    // The compiler's lossless stream is ordered and non-overlapping.
    for (const auto& t : tokens) {
        auto type = tokenType(t.kind);
        if (!type) continue;
        auto begin = t.range.begin.offset, end = t.range.end.offset;
        if (begin > end || end > text.size()) continue;
        // Split multiline tokens. Do not color CRLF or LF bytes.
        while (begin < end) {
            auto newline = text.find('\n', begin);
            auto segmentEnd = std::min(newline, end);
            if (newline != std::string::npos && segmentEnd == newline && segmentEnd > begin &&
                text[segmentEnd - 1] == '\r') --segmentEnd;
            // A span may end at CR within a CRLF. SourceFile handles this boundary.
            if (segmentEnd > begin) {
                auto a = position(source, begin), b = position(source, segmentEnd);
                if (a.line == b.line && b.character > a.character &&
                    (a.line > lastLine || (a.line == lastLine && a.character >= lastEnd))) {
                    const auto deltaLine = a.line - lastLine;
                    const auto deltaStart = deltaLine ? a.character : a.character - lastColumn;
                    data.insert(data.end(), {deltaLine, deltaStart, b.character - a.character,
                                             static_cast<::lsp::Uint>(*type), 0});
                    lastLine = a.line;
                    lastColumn = a.character;
                    lastEnd = b.character;
                }
            }
            if (newline == std::string::npos || newline >= end) break;
            begin = newline + 1;
        }
    }
    return data;
}

} // namespace

std::vector<std::string> semanticTokenTypes(bool cpp) {
    std::vector<std::string> result{"type", "property", "string", "comment", "operator", "keyword"};
    if (cpp) for (auto name : {"variable","function","method","class","struct","enum","enumMember","namespace","parameter","macro","number","modifier","typeParameter","interface","decorator","event","concept","unknown"}) result.emplace_back(name);
    return result;
}

std::vector<::lsp::Uint> encodeSemanticTokens(const tooling::Analysis& analysis) {
    if (!analysis.completeSource) return {};
    try {
        return encodeTokens(analysis.source, analysis.tokens);
    } catch (const std::invalid_argument&) {
        return {};
    } catch (const std::out_of_range&) {
        return {};
    }
}

std::vector<::lsp::Uint> encodeMappedTokens(std::vector<MappedToken> tokens) {
    std::stable_sort(tokens.begin(), tokens.end(), [](auto a, auto b) {
        return a.line < b.line || (a.line == b.line && a.column < b.column);
    });
    std::vector<::lsp::Uint> out;
    ::lsp::Uint line=0, col=0, end=0;
    for (auto t:tokens) {
        if (!t.length || (t.line==line && t.column<end))continue;
        auto dl=t.line-line;
        out.insert(out.end(),{dl,dl?t.column:t.column-col,t.length,t.kind,0});
        line=t.line;col=t.column;end=col+t.length;
    }
    return out;
}
std::vector<::lsp::Uint> mergeSemanticTokens(const std::vector<::lsp::Uint>& lbx, const std::vector<::lsp::Uint>& cpp) {
    auto decode=[](const auto& data) {
        std::vector<MappedToken> out; ::lsp::Uint line=0,col=0;
        for(std::size_t i=0;i+4<data.size();i+=5){line+=data[i];col=data[i]?data[i+1]:col+data[i+1];out.push_back({line,col,data[i+2],data[i+3]});}
        return out;
    };
    const auto markup=decode(lbx);auto result=markup;const auto native=decode(cpp);
    // Both streams are sorted and non-overlapping. Prefer LBX at overlaps,
    // including markup inside expressions, with a linear sweep.
    auto b=markup.begin();
    for(auto t:native){
        while(b!=markup.end()&&(b->line<t.line||(b->line==t.line&&b->column+b->length<=t.column)))++b;
        if(b==markup.end()||b->line!=t.line||b->column>=t.column+t.length)result.push_back(t);
    }
    return encodeMappedTokens(std::move(result));
}

} // namespace lbx::lsp
