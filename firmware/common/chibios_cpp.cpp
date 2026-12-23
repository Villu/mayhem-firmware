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
    auto* const p = reinterpret_cast<volatile uint32_t*>(__heap_end__) - 2;
    p[0] = 0x4F4F4D21;
    p[1] = size;
}

static chibios::LowMemoryHook g_low_memory_hook = nullptr;

namespace chibios {

void set_low_memory_hook(LowMemoryHook hook) {
    g_low_memory_hook = hook;
}

} /* namespace chibios */

static void* alloc_or_stop(size_t size) {
    void* p = chHeapAlloc(0x0, size);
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
