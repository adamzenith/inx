#pragma once
#include <cstdint>

// Saved indices refer to the old layout. Scale before checking bounds in the new one.
inline int readerPageIndex(int page, int oldCount, int newCount) {
  if (newCount <= 0 || page < 0) return 0;
  if (page == UINT16_MAX) return newCount - 1;
  if (oldCount > 0 && page < oldCount) return static_cast<int>(static_cast<uint32_t>(page) * newCount / oldCount);
  return page < newCount ? page : 0;
}
