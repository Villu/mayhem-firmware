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

#ifndef __CHIBIOS_CPP_H__
#define __CHIBIOS_CPP_H__

#include <cstddef>

/* Override new/delete to use Chibi/OS heap functions */
/* NOTE: Do not inline these, it doesn't work. ;-) */
void* operator new(size_t size);
void* operator new[](size_t size);
void operator delete(void* p);
void operator delete[](void* p);
void operator delete(void* ptr, std::size_t);
void operator delete[](void* ptr, std::size_t);

namespace chibios {

size_t heap_size();
size_t heap_used();

/* Asked when an allocation cannot be served, before the device stops on "Out of
 * Memory". Whoever holds memory it can do without releases some and returns true, and
 * the allocation is tried again; false means there was nothing left to give. It can be
 * called from any thread. */
using LowMemoryHook = bool (*)(size_t wanted);
void set_low_memory_hook(LowMemoryHook hook);

#if defined(LPC43XX_M0)
/* Gives what is left of the core to the heap, where it joins a freed block beside it.
 * operator new does this by itself before it gives up; for code that asks the heap
 * directly whether something would fit. False when there was nothing to give. */
bool heap_take_core();
#endif

} /* namespace chibios */

#endif /*__CHIBIOS_CPP_H__*/
