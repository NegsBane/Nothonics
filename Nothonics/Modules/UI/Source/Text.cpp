#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Text.h>

#include "Unicode.h"

namespace nt::ui {

namespace {

constexpr u32 kTabWidth = 4; // spaces

// Needs more than one glyph after the other
bool isComplex(char32_t c) {
    if (c < 0x300) return c == 0xAD;
    const unicode::Properties p = unicode::properties(c);
    return p.mark() || (p.bidi() != unicode::Bidi::L && p.bidi() != unicode::Bidi::ON && p.bidi() != unicode::Bidi::EN && p.bidi() != unicode::Bidi::ET && p.bidi() != unicode::Bidi::WS) ||
           p.joining() != unicode::Joining::U || unicode::ignorable(c);
}

bool turnsRight(char32_t c) {
    using enum unicode::Bidi;
    if (c < 0x590) return false;
    const unicode::Bidi b = unicode::properties(c).bidi();
    return b == R || b == AL || b == AN || b == RLE || b == RLO || b == RLI || b == FSI || b == LRI || b == LRE || b == LRO;
}

} // namespace

// Fills m_shaped and m_placed (in reading order) from m_characters.
void TextLayout::shapeParagraph(bool directions, u8& level) {
    const FontFamily& family = *m_style.family;
    const u32 count = m_characters.size();
    m_placed.clear();
    m_shaped.clear();
    level = m_style.direction == TextDirection::RightToLeft ? 1 : 0;
    if (directions) {
        const u8 base = m_style.direction == TextDirection::Auto ? 2 : level;
        level = unicode::resolveLevels(m_codepoints.span(), base, m_levels);
    }
    // Runs of one font, script and direction
    u32 font = 0, script = 0;
    m_run.clear();
    const auto finishRun = [&](u32 end) {
        if (m_run.empty()) return;
        const bool rightToLeft = directions && (m_levels[m_run[0].character] & 1);
        const u32 first = m_run[0].character;
        family.fonts[font]->shape(m_run, script, rightToLeft, m_style.ligatures);
        for (u32 g = 0; g < m_run.size(); ++g) {
            const ShapedGlyph& s = m_run[g];
            if (g == 0 || s.character != m_run[g - 1].character) {
                const char32_t c = m_codepoints[s.character];
                m_placed.push({m_shaped.size(), 0, s.character, 0, s.advance * m_style.size, c == U' ' || c == U'\t' || c == 0x3000});
            }
            m_shaped.push({s.glyph, static_cast<u16>(font), s.offset.x * m_style.size, s.offset.y * m_style.size, 0});
            ++m_placed.back().glyphCount;
        }
        // Characters up to the next cluster belong to one
        u32 next = end;
        for (u32 p = m_placed.size(); p > 0 && m_placed[p - 1].firstCharacter >= first; --p) {
            Placed& glyph = m_placed[p - 1];
            glyph.characterCount = next - glyph.firstCharacter;
            next = glyph.firstCharacter;
        }
        m_run.clear();
    };
    for (u32 i = 0; i < count; ++i) {
        const char32_t c = m_codepoints[i];
        const bool rightToLeft = directions && (m_levels[i] & 1);
        const char32_t shown = c == U'\t' ? U' ' : rightToLeft ? unicode::mirrored(c) : c;
        const bool mark = unicode::properties(c).mark() || unicode::ignorable(c);
        u32 found = 0, glyph = 0;
        // Marks and joiners stay with their letter if its font has them
        if (mark && !m_run.empty()) {
            found = font;
            glyph = family.fonts[font]->glyph(shown);
        }
        if (glyph == 0) family.find(shown, found, glyph);
        if (glyph == 0 && unicode::ignorable(c)) found = m_run.empty() ? found : font;
        const u32 own = scriptOf(c);
        const bool breaks = !m_run.empty() && (found != font || (own != 0 && script != 0 && own != script) || (directions && m_levels[i] != m_levels[i - 1]) || c == U'\t' ||
                                               m_codepoints[i - 1] == U'\t');
        if (breaks) {
            finishRun(i);
            script = 0;
        }
        if (m_run.empty()) font = found, script = 0;
        if (own != 0) script = own;
        ShapedGlyph g;
        g.glyph = glyph;
        g.codepoint = c;
        g.character = mark && !m_run.empty() ? m_run.back().character : i;
        m_run.push(g);
    }
    finishRun(count);
}

// Clusters `first` to `end` become the last line, which has `width` without the spaces at its end.
void TextLayout::finishLine(u32 first, u32 end, f32 width, u8 level, bool directions) {
    Line& line = m_lines.back();
    line.firstGlyph = m_glyphs.size();
    line.firstCluster = m_clusters.size();
    line.width = width;
    line.rightToLeft = level & 1;
    m_size.x = max(m_size.x, width);
    const auto place = [&](u32 index, f32 x) {
        const Placed& p = m_placed[index];
        Cluster& cluster = m_clusters[line.firstCluster + index - first];
        cluster.x = x;
        for (u32 g = 0; g < p.glyphCount; ++g) {
            Glyph glyph = m_shaped[p.firstGlyph + g];
            glyph.x += x;
            glyph.offset = cluster.begin;
            m_glyphs[line.firstGlyph + p.firstGlyph - m_placed[first].firstGlyph + g] = glyph;
        }
    };
    if (end > first) {
        const u32 glyphs = m_placed[end - 1].firstGlyph + m_placed[end - 1].glyphCount - m_placed[first].firstGlyph;
        m_glyphs.resize(line.firstGlyph + glyphs);
        m_clusters.resize(line.firstCluster + end - first);
    }
    for (u32 i = first; i < end; ++i) {
        const Placed& p = m_placed[i];
        Cluster& cluster = m_clusters[line.firstCluster + i - first];
        cluster = {m_characters[p.firstCharacter].begin, m_characters[p.firstCharacter + p.characterCount - 1].end, 0.0f, p.advance, 0, false};
        for (u32 c = 0; c < p.characterCount; ++c) {
            const char32_t code = m_codepoints[p.firstCharacter + c];
            if (c == 0 || (code >= 0x300 && !unicode::properties(code).mark() && !unicode::ignorable(code)) || code < 0x300) ++cluster.parts;
        }
    }
    f32 x = 0.0f;
    if (!directions) {
        if (level & 1) { // nothing but spaces and signs
            for (u32 i = first; i < end; ++i) x += m_placed[i].advance;
            x = width - x;
        }
        for (u32 i = first; i < end; ++i) place(i, x), x += m_placed[i].advance;
    } else if (end > first) {
        const u32 from = m_placed[first].firstCharacter, to = m_placed[end - 1].firstCharacter + m_placed[end - 1].characterCount;
        Array<u8> levels, clusters;
        for (u32 c = from; c < to; ++c) levels.push(m_levels[c]);
        unicode::resetWhitespace(m_codepoints.span().subspan(from, to - from), level, levels.span());
        for (u32 i = first; i < end; ++i) clusters.push(levels[m_placed[i].firstCharacter - from]);
        Array<u32> order;
        unicode::visualOrder(clusters.span(), order);
        if (level & 1) { // the spaces at the end stick out at the left
            f32 whole = 0.0f;
            for (u32 i = first; i < end; ++i) whole += m_placed[i].advance;
            x = width - whole;
        }
        for (const u32 o : order) {
            place(first + o, x);
            x += m_placed[first + o].advance;
            m_clusters[line.firstCluster + o].rightToLeft = clusters[o] & 1;
        }
    }
    line.glyphCount = m_glyphs.size() - line.firstGlyph;
    line.clusterCount = m_clusters.size() - line.firstCluster;
}

void TextLayout::build(const TextStyle& style, StringView text, f32 wrapWidth, TextAlign align) {
    m_style = style;
    m_glyphs.clear();
    m_clusters.clear();
    m_lines.clear();
    m_size = {};
    m_ascent = m_lineHeight = 0.0f;
    m_lines.push({});
    if (!style.family || style.family->fonts.empty()) return;
    const FontFamily& family = *style.family;
    const FontMetrics& metrics = family.fonts[0]->metrics();
    m_ascent = metrics.ascent * style.size;
    m_lineHeight = ceil(metrics.lineHeight() * style.size);
    const f32 space = family.fonts[0]->advance(family.fonts[0]->glyph(U' ')) * style.size;
    bool ligatures = false;
    for (const Font* font : family.fonts) ligatures = ligatures || (style.ligatures && font->hasLigatures());

    for (usize at = 0;;) {
        // One paragraph
        m_characters.clear();
        m_codepoints.clear();
        bool complex = ligatures, directions = false, newLine = false, simpleBreaks = true;
        u32 finish = static_cast<u32>(text.size());
        while (at < text.size()) {
            const u32 begin = static_cast<u32>(at);
            const char32_t c = decodeUtf8(text, at);
            if (c == U'\r') continue;
            if (c == U'\n') {
                newLine = true;
                finish = begin;
                break;
            }
            complex = complex || isComplex(c);
            directions = directions || turnsRight(c);
            simpleBreaks = simpleBreaks && ((c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') || c == U' ' || c == U'.' || c == U',');
            m_characters.push({c, begin, static_cast<u32>(at)});
            m_codepoints.push(c);
        }
        const u32 count = m_characters.size();
        u8 level = style.direction == TextDirection::RightToLeft ? 1 : 0;
        directions = directions || (level == 1 && count > 0);
        if (complex || directions) {
            shapeParagraph(directions, level);
        } else {
            // One glyph for each character
            m_shaped.clear();
            m_placed.clear();
            u32 previousGlyph = 0, previousFont = kMaxU32;
            for (u32 i = 0; i < count; ++i) {
                const char32_t c = m_codepoints[i];
                u32 font = 0, glyph = 0;
                family.find(c == U'\t' ? U' ' : c, font, glyph);
                const Font& source = *family.fonts[font];
                if (font == previousFont) m_placed[i - 1].advance += source.kerning(previousGlyph, glyph) * style.size;
                m_placed.push({i, 1, i, 1, source.advance(glyph) * style.size, c == U' ' || c == U'\t' || c == 0x3000});
                m_shaped.push({glyph, static_cast<u16>(font), 0.0f, 0.0f, 0});
                previousGlyph = glyph;
                previousFont = c == U'\t' ? kMaxU32 : font;
            }
        }
        const u32 clusters = m_placed.size();
        if (wrapWidth > 0.0f && !simpleBreaks) unicode::lineBreaks(m_codepoints.span(), m_breaks);

        // Into lines
        f32 x = 0.0f;       // with the spaces so far
        f32 solid = 0.0f;   // without those at the end
        u32 solidEnd = 0;   // the cluster after the last one that is no space
        u32 first = 0;
        struct {
            u32 next = kMaxU32, end = 0; // cluster the next line starts with, and the one after this line's last visible one
            f32 width = 0.0f, x = 0.0f;
        } stop; // the last place to break at
        const auto endLine = [&](u32 end, u32 visible, f32 width, u32 endByte, u32 nextByte) {
            NT_UNUSED(visible);
            Line& line = m_lines.back();
            line.end = endByte;
            const f32 top = line.top;
            finishLine(first, end, width, level, directions);
            Line next;
            next.begin = next.end = nextByte;
            next.top = top + m_lineHeight;
            next.firstGlyph = m_glyphs.size();
            next.firstCluster = m_clusters.size();
            m_lines.push(next);
            first = end;
            stop = {};
        };
        for (u32 i = 0; i < clusters; ++i) {
            Placed& p = m_placed[i];
            if (m_codepoints[p.firstCharacter] == U'\t' && space > 0.0f) {
                const f32 tab = space * static_cast<f32>(kTabWidth);
                p.advance = (floor(x / tab + 0.001f) + 1.0f) * tab - x;
            }
            if (wrapWidth > 0.0f && !p.blank && x + p.advance > wrapWidth && i > first) {
                if (stop.next == kMaxU32) stop = {i, solidEnd > first ? solidEnd : i, solid, x}; // in the middle of a long word
                const f32 moved = stop.x;
                const u32 next = stop.next, visible = stop.end;
                const u32 endByte = visible > first ? m_characters[m_placed[visible - 1].firstCharacter + m_placed[visible - 1].characterCount - 1].end : m_lines.back().begin;
                endLine(next, visible, stop.width, endByte, m_characters[m_placed[next].firstCharacter].begin);
                x -= moved;
                solid = max(solid - moved, 0.0f);
                solidEnd = max(solidEnd, first);
                // What moved down may be too long itself: once more for this one
                if (x + p.advance > wrapWidth && i > first) {
                    --i;
                    continue;
                }
            }
            x += p.advance;
            if (!p.blank) {
                solid = x;
                solidEnd = i + 1;
            }
            const u32 last = p.firstCharacter + p.characterCount - 1;
            const bool breaks = simpleBreaks ? p.blank && (i + 1 == clusters || !m_placed[i + 1].blank) : m_breaks.size() > last && m_breaks[last];
            if (wrapWidth > 0.0f && breaks && i + 1 < clusters) stop = {i + 1, solidEnd, solid, x};
        }
        const u32 next = static_cast<u32>(at);
        if (!newLine) {
            m_lines.back().end = finish;
            const f32 top = m_lines.back().top;
            finishLine(first, clusters, x, level, directions);
            m_size.y = top + m_lineHeight;
            break;
        }
        endLine(clusters, clusters, x, finish, next);
    }

    if (align != TextAlign::Left) {
        const f32 whole = wrapWidth > 0.0f ? wrapWidth : m_size.x;
        for (Line& line : m_lines) {
            line.x = (whole - line.width) * (align == TextAlign::Center ? 0.5f : 1.0f);
            for (u32 g = 0; g < line.glyphCount; ++g) m_glyphs[line.firstGlyph + g].x += line.x;
            for (u32 c = 0; c < line.clusterCount; ++c) m_clusters[line.firstCluster + c].x += line.x;
        }
        m_size.x = whole;
    }
}

// --- Carets ------------------------------------------------------------------------------------------------------

u32 TextLayout::lineOf(u32 offset) const {
    u32 line = 0;
    while (line + 1 < m_lines.size() && m_lines[line + 1].begin <= offset) ++line;
    return line;
}

Vec2 TextLayout::caretAt(u32 offset) const {
    const Line& line = m_lines[lineOf(offset)];
    for (u32 c = 0; c < line.clusterCount; ++c) {
        const Cluster& cluster = m_clusters[line.firstCluster + c];
        if (cluster.end <= offset) continue;
        // Within a ligature as if its letters were of one width
        f32 part = 0.0f;
        if (offset > cluster.begin && cluster.parts > 1) part = static_cast<f32>(offset - cluster.begin) / static_cast<f32>(cluster.end - cluster.begin);
        return {cluster.rightToLeft ? cluster.x + cluster.width * (1.0f - part) : cluster.x + cluster.width * part, line.top};
    }
    if (line.clusterCount == 0) return {line.x, line.top};
    const Cluster& last = m_clusters[line.firstCluster + line.clusterCount - 1];
    return {last.rightToLeft ? last.x : last.x + last.width, line.top};
}

u32 TextLayout::offsetAt(Vec2 position) const {
    u32 index = 0;
    while (index + 1 < m_lines.size() && position.y >= m_lines[index + 1].top) ++index;
    const Line& line = m_lines[index];
    f32 best = 3.4e38f;
    u32 offset = line.end;
    for (u32 c = 0; c < line.clusterCount; ++c) {
        const Cluster& cluster = m_clusters[line.firstCluster + c];
        const f32 away = max(max(cluster.x - position.x, position.x - (cluster.x + cluster.width)), 0.0f);
        if (away >= best) continue;
        best = away;
        f32 part = cluster.width > 0.0f ? clamp((position.x - cluster.x) / cluster.width, 0.0f, 1.0f) : 0.0f;
        if (cluster.rightToLeft) part = 1.0f - part;
        const u32 parts = max(static_cast<u32>(cluster.parts), 1u), chosen = static_cast<u32>(part * static_cast<f32>(parts) + 0.5f);
        offset = cluster.begin + (cluster.end - cluster.begin) * chosen / parts;
    }
    return min(offset, line.end);
}

void TextLayout::ranges(u32 begin, u32 end, Array<TextRange>& out) const {
    out.clear();
    for (u32 l = lineOf(begin); l < m_lines.size() && m_lines[l].begin <= end; ++l) {
        const Line& line = m_lines[l];
        const u32 start = out.size();
        for (u32 c = 0; c < line.clusterCount; ++c) {
            const Cluster& cluster = m_clusters[line.firstCluster + c];
            if (cluster.end <= begin || cluster.begin >= end || cluster.begin >= line.end) continue;
            const f32 bytes = static_cast<f32>(cluster.end - cluster.begin);
            f32 from = cluster.parts > 1 && begin > cluster.begin ? static_cast<f32>(begin - cluster.begin) / bytes : 0.0f;
            f32 to = cluster.parts > 1 && end < cluster.end ? static_cast<f32>(end - cluster.begin) / bytes : 1.0f;
            if (cluster.rightToLeft) {
                const f32 swapped = 1.0f - to;
                to = 1.0f - from;
                from = swapped;
            }
            const TextRange range{cluster.x + cluster.width * from, cluster.x + cluster.width * to, l};
            // Beside the one before it, on either side
            if (out.size() > start && abs(out.back().right - range.left) < 0.05f) out.back().right = range.right;
            else if (out.size() > start && abs(out.back().left - range.right) < 0.05f) out.back().left = range.left;
            else out.push(range);
        }
    }
}

Vec2 measureText(const TextStyle& style, StringView text, f32 wrapWidth) {
    TextLayout layout;
    layout.build(style, text, wrapWidth);
    return layout.size();
}

u32 nextCaret(StringView text, u32 offset) {
    usize at = offset;
    if (at >= text.size()) return static_cast<u32>(text.size());
    decodeUtf8(text, at);
    while (at < text.size()) {
        usize behind = at;
        const char32_t c = decodeUtf8(text, behind);
        if (c < 0x300 || !unicode::properties(c).mark()) break;
        at = behind;
    }
    return static_cast<u32>(at);
}

u32 previousCaret(StringView text, u32 offset) {
    u32 at = min(offset, static_cast<u32>(text.size()));
    while (at > 0) {
        const u32 from = at--;
        while (at > 0 && from - at < 4 && (static_cast<u8>(text[at]) & 0xC0) == 0x80) --at;
        usize next = at;
        const char32_t c = decodeUtf8(text, next);
        if (c < 0x300 || !unicode::properties(c).mark()) break;
    }
    return at;
}

} // namespace nt::ui
