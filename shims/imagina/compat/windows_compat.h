/*
  The parts of the Windows API that the calculation in Imagina uses.
*/
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>

// Imagina defines a different function with this name
#define pause imagina_pause

// Only needed to compile declarations for the user interface
using HWND = void *;
using HGLRC = void *;
using HDC = void *;
using UINT = unsigned;
using UINT_PTR = std::uintptr_t;
using WPARAM = std::uintptr_t;
using LPARAM = std::intptr_t;
using LRESULT = std::intptr_t;
#define CALLBACK

// The threads are only used for calculating, so there's no need to change these
using DWORD_PTR = std::uintptr_t;
enum { THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_ABOVE_NORMAL };
inline int GetCurrentThread() { return 0; }
inline void SetThreadPriority(int, int) {}
inline DWORD_PTR SetThreadAffinityMask(int, DWORD_PTR) { return 0; }

struct MEMORYSTATUSEX {
  std::uint32_t dwLength;
  std::uint64_t ullTotalPhys;
};

inline void GlobalMemoryStatusEx(MEMORYSTATUSEX *status) {
  status->ullTotalPhys =
      std::uint64_t(sysconf(_SC_PHYS_PAGES)) * sysconf(_SC_PAGESIZE);
}

// Reserves addresses, and then allocates memory for them. Linux allocates memory
// when it's first used, so there's no need to do the second part. The size is
// stored in the first page, because VirtualFree() isn't given it.
enum { MEM_COMMIT = 1, MEM_RESERVE = 2, MEM_DECOMMIT = 4, MEM_RELEASE = 8 };
enum { PAGE_READWRITE };

constexpr std::size_t virtual_header = 1 << 16;

inline void *VirtualAlloc(void *address, std::size_t size, int type, int) {
  if (!(type & MEM_RESERVE))
    return address;
  void *p = mmap(nullptr, size + virtual_header, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (p == MAP_FAILED)
    return nullptr;
  std::memcpy(p, &size, sizeof size);
  return static_cast<char *>(p) + virtual_header;
}

inline void VirtualFree(void *address, std::size_t size, int type) {
  if (!address)
    return;
  if (type == MEM_DECOMMIT) {
    if (size)
      madvise(address, size, MADV_DONTNEED);
    return;
  }
  void *p = static_cast<char *>(address) - virtual_header;
  std::memcpy(&size, p, sizeof size);
  munmap(p, size + virtual_header);
}
