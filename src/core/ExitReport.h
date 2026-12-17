#pragma once

// Why the game quit, in OBVR.log, when it quits by itself.
//
// Oblivion has silent ways out: MessageHandler::Error (PC1.2.1 0x00494390)
// and MemoryHeap::InitHeap's failure call ExitProcess(0) without a box or a
// log, and no crash logger sees it - there is no exception. A player's "the
// game crashes when I enter or leave a building with LOD on" (2026-12-17) and
// the harness's runs with JALOD ended that way: no crash log, exit code 0.
//
// So Oblivion.exe's import of kernel32's ExitProcess goes through OBVR
// (platform/ImportHook.h): one block of lines - the exit code, the caller, the
// code addresses on the stack, the 32-bit address space left (free in total
// and the largest free block) - then the real ExitProcess. A normal quit from
// the menu writes the same block; the caller tells them apart.

namespace obvr::exitreport {

// Puts the import in place once; later calls do nothing. Safe every frame.
void InstallOnce();

}  // namespace obvr::exitreport
