#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>

// Continue hang (Switch 2 turn 86, 2026-11-21): after Continue the game opened the save (content create 'save'
// mode=3) and its I/O thread read user01/save.bin, then no scene load followed and the menu kept presenting with
// the CPU idle: a guest thread waiting for something that never came. The fixed guest dumps only run on a GPU
// stall or with LO_GUEST_DUMPS=1, so that log could not show which wait it was. This marks a save opened for
// reading; the exit watchdog (os/switch/switch_runtime.cpp) dumps the guest thread states when no load follows
// within 10 s.
// Only opens on the guest's main thread count: that is where Continue / Load opens the chosen save. The save list
// opens every save with the same mode on the game's I/O thread, and nothing loads after that (53 logs: 1092 such
// opens). A save made on the world map loads without a "scene load" line, so the loader starting clears it as well.
namespace save_load_watch
{
inline std::atomic<uint64_t> g_openedNs{0};
inline thread_local bool t_guestMain = false; // set in main.cpp before the guest starts

inline uint64_t NowNs()
{
    return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

inline void MarkGuestMainThread() { t_guestMain = true; }
inline void SaveOpened() { if (t_guestMain) g_openedNs.store(NowNs(), std::memory_order_relaxed); }
inline void LoadStarted() { g_openedNs.store(0, std::memory_order_relaxed); }

// Milliseconds since a save was opened with no load after it (0: none pending). Take() also clears it.
inline uint64_t PendingMs()
{
    const uint64_t opened = g_openedNs.load(std::memory_order_relaxed);
    return opened ? (NowNs() - opened) / 1'000'000ull : 0;
}
inline void Take() { g_openedNs.store(0, std::memory_order_relaxed); }
}
