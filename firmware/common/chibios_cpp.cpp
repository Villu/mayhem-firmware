/*
 * Copyright (C) 2014 Jared Boone, ShareBrained Technology, Inc.
 *
 * This file is part of PortaPack.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */

#include "chibios_cpp.hpp"

#include <cstdint>

#include <ch.h>

// "Out of Memory" on its own says nothing about why, and the panic screen is all
// there is afterwards. The number that decides it is the size that could not be
// served: a four-figure request means the budget is too tight, a two-figure one
// means the heap is fragmented, and they call for opposite fixes.
//
// Only the store happens here. Formatting it cost one of the external applications
// 900 bytes and broke their 32 kB ceiling, so the panic screen prints it instead.
size_t g_oom_size = 0;

// The same number, left in the last two words of the M0's RAM, which start-up does not
// clear: after a restart `read_memory 0x2000FFF8` still shows what could not be served
// (0x4F4F4D21 "OOM!" and the size). For tests where nobody is there to read the screen.
extern "C" uint8_t __heap_end__[];
static void note_oom(size_t size) {
    g_oom_size = size;
#if defined(LPC43XX_M0)
    auto* const p = reinterpret_cast<volatile uint32_t*>(__heap_end__) - 2;
    p[0] = 0x4F4F4D21;
    p[1] = size;
#endif
}

static chibios::LowMemoryHook g_low_memory_hook = nullptr;

namespace chibios {

void set_low_memory_hook(LowMemoryHook hook) {
    g_low_memory_hook = hook;
}

} /* namespace chibios */

#if defined(LPC43XX_M0)
// The heap takes from the "core" (the top of the RAM, never handed out yet) only when no
// freed block is large enough, and what it took never goes back. So after a large menu
// has been open and closed, the free memory is freed blocks below and the rest of the
// core above, side by side but not one piece: with 7 kB freed next to 14 kB of core, a
// request for 14.5 kB failed with 30 kB free. (The Mesh app after a visit to the Receive
// menu.)
//
// This hands all that is left of the core to the heap as one block and frees it, which
// joins it to a freed block that ends where it starts. From then on the core is empty
// and everything is the heap's: chCoreStatus() reads next to nothing, so free memory is
// chibios::heap_size() - chibios::heap_used(). Nothing in the application takes from the
// core directly. The last 16 bytes stay out: note_oom()'s two words are there.
namespace chibios {

bool heap_take_core() {
    // The heap's own address is private to the kernel; a block's header has it.
    void* const probe = chHeapAlloc(0x0, 1);
    if (probe == nullptr) return false;
    MemoryHeap* const heap = (static_cast<union heap_header*>(probe) - 1)->h.u.heap;
    chHeapFree(probe);

    constexpr size_t keep = 16;
    const size_t core = chCoreStatus();
    if (core < keep + sizeof(union heap_header) + 64) return false;
    const size_t bytes = (core - keep) & ~static_cast<size_t>(MEM_ALIGN_SIZE - 1);
    auto* const block = static_cast<union heap_header*>(chCoreAlloc(bytes));
    if (block == nullptr) return false; /* another thread was quicker */
    block->h.u.heap = heap;
    block->h.size = bytes - sizeof(union heap_header);
    chHeapFree(block + 1);
    return true;
}

} /* namespace chibios */
#endif

static void* alloc_or_stop(size_t size) {
    void* p = chHeapAlloc(0x0, size);
#if defined(LPC43XX_M0)
    if (p == nullptr && chibios::heap_take_core())
        p = chHeapAlloc(0x0, size);
#endif
    while (p == nullptr && g_low_memory_hook && g_low_memory_hook(size))
        p = chHeapAlloc(0x0, size);
    if (p == nullptr) {
        note_oom(size);
        chDbgPanic("Out of Memory");
    }
    return p;
}

void* operator new(size_t size) {
    return alloc_or_stop(size);
}

void* operator new[](size_t size) {
    return alloc_or_stop(size);
}

void operator delete(void* p) noexcept {
    chHeapFree(p);
}

void operator delete[](void* p) noexcept {
    chHeapFree(p);
}

void operator delete(void* ptr, std::size_t) noexcept {
    ::operator delete(ptr);
}

void operator delete[](void* ptr, std::size_t) noexcept {
    ::operator delete(ptr);
}

extern uint8_t __heap_base__[];
extern uint8_t __heap_end__[];

namespace chibios {

size_t heap_size() {
    return __heap_end__ - __heap_base__;
}

size_t heap_used() {
    const auto core_free = chCoreStatus();
    size_t heap_free = 0;
    chHeapStatus(NULL, &heap_free);
    return heap_size() - (core_free + heap_free);
}

} /* namespace chibios */
