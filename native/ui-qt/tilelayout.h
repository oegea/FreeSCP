//---------------------------------------------------------------------------
// tilelayout.h — where the files stand in the views without columns (filelist.h): large and small icons in lines from left to right, the list in columns
// from top to bottom, as in Windows' Explorer. Pure arithmetic: no Qt; unit-tested.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TILELAYOUT_H
#define WINSCP_UIQT_TILELAYOUT_H

#include <algorithm>

struct TileLayout
{
  bool downwards = false;               // the list: a column is filled first, and it scrolls sideways
  int width = 1, height = 1;            // of a tile
  int viewWidth = 1, viewHeight = 1;    // what is seen
  int count = 0;

  struct Point { int x, y; };
  // how many stand side by side in a line, or below each other in a column
  int perLine() const { return downwards ? std::max(1, viewHeight / height) : std::max(1, viewWidth / width); }
  int lines() const { return (count + perLine() - 1) / perLine(); }
  // the place of a tile, from the beginning of the whole list
  Point place(int i) const { const int n = perLine(); return downwards ? Point{ i / n * width, i % n * height } : Point{ i % n * width, i / n * height }; }
  int contentWidth() const { return downwards ? lines() * width : 0; }          // (0: nothing to scroll that way)
  int contentHeight() const { return downwards ? 0 : lines() * height; }
  // the tile at a place, -1 if there is none
  int at(int x, int y) const
  {
    if (x < 0 || y < 0) return -1;
    const int n = perLine(), along = downwards ? y / height : x / width, line = downwards ? x / width : y / height;
    const int i = line * n + along;
    return along < n && i < count ? i : -1;
  }
  // the tile whose place comes last before there: for marking with the mouse. -1: before the first one
  int upTo(int x, int y) const
  {
    const int n = perLine(), along = downwards ? y / height : x / width, line = downwards ? x / width : y / height;
    if (x < 0 || y < 0) return (downwards ? x < 0 : y < 0) ? -1 : std::min(count - 1, line * n);
    return std::min(count - 1, line * n + std::min(n - 1, along));
  }
  // Where the arrow keys lead; the same one if there is nothing that way
  int moved(int i, int dx, int dy) const
  {
    const int step = downwards ? dy + dx * perLine() : dx + dy * perLine(), to = i + step;
    return to < 0 || to >= count ? i : to;
  }
  // as many as are seen at once
  int page() const { return std::max(1, perLine() * std::max(1, (downwards ? viewWidth / width : viewHeight / height))); }
};
#endif
