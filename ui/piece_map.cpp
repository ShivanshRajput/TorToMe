#include "piece_map.hpp"
#include "progress_bar.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace ui {

namespace {

const char* RESET = "\033[0m";
const char* BOLD  = "\033[1m";
const char* DIM   = "\033[2m";
const char* LINE  = "\033[2K";

struct Rgb { int r; int g; int b; };

// Shades of one green; pink is the only other colour, so that rare pieces stand out
const Rgb kMissing {0x24, 0x2B, 0x2E};
const Rgb kHave    {0x1D, 0x9E, 0x75};
const Rgb kArriving{0x6F, 0xF2, 0xC0};
const Rgb kRare    {0xF7, 0xA8, 0xC4}; // one peer has it
const Rgb kNobody  {0xC4, 0x2E, 0x6B}; // no connected peer has it
const Rgb kSkipped {0x15, 0x18, 0x1B};

Rgb blend(const Rgb& a, const Rgb& b, double t) {
    auto mix = [t](int x, int y) { return static_cast<int>(x + (y - x) * t + 0.5); };
    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

// What one block shows. Shares are 0..1 of the part of the block the user wants.
struct Block {
    double filled = 0.0;
    double arriving = 0.0;
    double rare = 0.0;
    double nobody = 0.0;
    bool skipped = false;
    bool complete() const { return !skipped && filled >= 1.0 - 1e-6; }
};

// Every block is an equal slice of the torrent: many pieces, one piece, or part of one.
// A piece fills from its start, so a large piece grows block by block.
Block makeBlock(const std::vector<MapPiece>& pieces, int index, int count) {
    Block block;
    if (pieces.empty()) return block;
    const double size = static_cast<double>(pieces.size()) / count;
    const double begin = index * size;
    const double end = begin + size;
    double wanted = 0.0;
    for (std::size_t p = static_cast<std::size_t>(begin); p < pieces.size() && static_cast<double>(p) < end; ++p) {
        const MapPiece& piece = pieces[p];
        const double start = static_cast<double>(p);
        const double overlap = std::min(end, start + 1.0) - std::max(begin, start);
        if (piece.skipped || overlap <= 1e-9) continue;
        wanted += overlap;
        block.filled += std::max(0.0, std::min(end, start + piece.filled) - std::max(begin, start));
        if (piece.arriving) block.arriving += overlap;
        if (piece.rare) block.rare += overlap;
        if (piece.rare && piece.nobody) block.nobody += overlap;
    }
    if (wanted <= 0.0) {
        block.skipped = true;
        return block;
    }
    block.filled /= wanted;
    block.arriving /= wanted;
    block.rare /= wanted;
    block.nobody /= wanted;
    return block;
}

Rgb blockColor(const Block& b) {
    if (b.skipped) return kSkipped;
    if (b.complete()) return kHave;
    // Unfinished blocks stay clearly darker than finished ones
    const Rgb base = blend(kMissing, kHave, b.filled * 0.65);
    if (b.arriving > 0.0) return blend(base, kArriving, 0.2 + 0.6 * b.filled * b.arriving);
    if (b.rare > 0.0) return blend(kRare, kNobody, b.nobody / b.rare);
    return base;
}

const char* plainBlock(const Block& b) {
    if (b.skipped) return "  ";
    if (b.complete()) return "██";
    if (b.arriving > 0.0) return "▒▒";
    if (b.rare > 0.0) return "!!";
    return b.filled > 0.0 ? "░░" : "··";
}

// Closest shade for 256-colour terminals, from our own colours only so no other hue
// sneaks in
int nearest256(const Rgb& c) {
    struct Shade { int code; Rgb rgb; };
    static const Shade shades[] = {
        {233, {18, 18, 18}}, {235, {38, 38, 38}}, {236, {48, 48, 48}}, {22, {0, 95, 0}},
        {29, {0, 135, 95}}, {35, {0, 175, 95}}, {36, {0, 175, 135}}, {42, {0, 215, 135}},
        {79, {95, 215, 175}}, {86, {95, 255, 215}}, {211, {255, 135, 175}}, {218, {255, 175, 215}}, {168, {215, 95, 135}}, {161, {215, 0, 95}}};
    int best = 0;
    int best_distance = 1 << 30;
    for (const Shade& s : shades) {
        const int r = s.rgb.r - c.r, g = s.rgb.g - c.g, b = s.rgb.b - c.b;
        const int distance = r * r + 2 * g * g + b * b;
        if (distance < best_distance) {
            best_distance = distance;
            best = s.code;
        }
    }
    return best;
}

std::string colorCode(const Rgb& c, bool background, ColorMode mode) {
    if (mode == ColorMode::None) return "";
    std::string out = background ? "\033[48;" : "\033[38;";
    if (mode == ColorMode::TrueColor) {
        out += "2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b);
    } else {
        out += "5;" + std::to_string(nearest256(c));
    }
    return out + "m";
}

std::string header(const std::vector<MapPiece>& pieces, int full_width, ColorMode mode) {
    std::size_t have = 0;
    bool any_skipped = false;
    for (const MapPiece& p : pieces) {
        if (p.skipped) any_skipped = true;
        else if (p.filled >= 1.0) ++have;
    }
    const std::string title = pieces.empty()
        ? "Pieces"
        : "Pieces " + std::to_string(have) + "/" + std::to_string(pieces.size());

    struct Item { const char* label; Rgb color; const char* plain; };
    const Item items[] = {{"have", kHave, "█"}, {"arriving", kArriving, "▒"}, {"missing", kMissing, "·"},
                          {"rare", kNobody, "!"}, {"skipped", kSkipped, "_"}};
    std::string legend;
    int width = 0;
    for (const Item& item : items) {
        if (!any_skipped && std::strcmp(item.label, "skipped") == 0) continue;
        if (width) { legend += "  "; width += 2; }
        if (mode != ColorMode::None && std::strcmp(item.label, "rare") == 0) {
            legend += colorCode(kRare, false, mode) + "■"; // light and dark pink
            ++width;
        }
        legend += colorCode(item.color, false, mode) + (mode == ColorMode::None ? item.plain : "■")
                + RESET + DIM + " " + item.label + RESET;
        width += 2 + static_cast<int>(std::strlen(item.label));
    }
    const int gap = full_width - static_cast<int>(title.size()) - width;
    return std::string(BOLD) + title + RESET + std::string(static_cast<std::size_t>(std::max(1, gap)), ' ') + legend;
}

} // namespace

ColorMode detectColorMode() {
    if (const char* no = std::getenv("NO_COLOR"); no && *no) return ColorMode::None;
#if defined(_WIN32)
    return ColorMode::TrueColor; // supported by every Windows version we run on
#else
    const char* ct = std::getenv("COLORTERM");
    if (ct && (std::strcmp(ct, "truecolor") == 0 || std::strcmp(ct, "24bit") == 0)) {
        return ColorMode::TrueColor;
    }
    return ColorMode::Color256;
#endif
}

bool pieceMapFits(int cols, int rows) {
    return cols >= kPieceMapMinCols && rows >= kPieceMapBlocksDown;
}

std::string renderPieceMap(const std::vector<MapPiece>& pieces, int cols, int rows, ColorMode mode) {
    std::string out = std::string(LINE) + "\n" + LINE;
    if (!pieceMapFits(cols, rows)) {
        const std::string hint = "Enlarge the window to see the piece map";
        return out + DIM + hint.substr(0, static_cast<std::size_t>(std::max(0, cols - 1))) + RESET + "\n";
    }
    const int across = progressLineWidth(cols) / 2;
    out += header(pieces, across * 2, mode) + "\n";
    for (int y = 0; y < kPieceMapBlocksDown; ++y) {
        out += LINE;
        std::string last; // skip colour codes that would not change anything
        for (int x = 0; x < across; ++x) {
            const Block block = makeBlock(pieces, y * across + x, across * kPieceMapBlocksDown);
            if (mode == ColorMode::None) {
                out += plainBlock(block);
                continue;
            }
            const std::string code = colorCode(blockColor(block), true, mode);
            if (code != last) out += code;
            last = code;
            out += "  ";
        }
        out += std::string(RESET) + "\n";
    }
    return out;
}

} // namespace ui
