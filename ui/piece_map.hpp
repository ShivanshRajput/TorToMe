#ifndef UI_PIECE_MAP_HPP
#define UI_PIECE_MAP_HPP

#include <string>
#include <vector>

namespace ui {

struct MapPiece {
    double filled = 0.0;   // how much of it has arrived, 0..1
    bool arriving = false; // being downloaded right now
    bool rare = false;     // missing, and at most one connected peer has it
    bool nobody = false;   // rare, and no connected peer has it at all
    bool skipped = false;  // belongs only to files the user did not select
};

enum class ColorMode { TrueColor, Color256, None };
ColorMode detectColorMode();

// Square blocks, each 2 characters wide and 1 line high. The grid is always 10 blocks
// high and as wide as the progress bar line: 39 blocks at 80 columns, 45 at most.
constexpr int kPieceMapBlocksDown = 10;
constexpr int kPieceMapMinCols = 80;
constexpr int kPieceMapHeaderRows = 2;                       // blank line + title/legend

// Whether the grid fits, given the window width and the lines free below the header
bool pieceMapFits(int cols, int rows);

// Returns the header and grid, or a short hint if they do not fit. Every line clears
// itself first. `pieces` is empty until the torrent's file list is known.
std::string renderPieceMap(const std::vector<MapPiece>& pieces, int cols, int rows, ColorMode mode);

} // namespace ui

#endif // UI_PIECE_MAP_HPP
