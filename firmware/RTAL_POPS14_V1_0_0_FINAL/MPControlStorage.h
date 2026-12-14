// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "MPLibraryNames.h"
// Core-0 control and library worker persistent state. Construct once in PSRAM.
// store and loadedProject are exclusively worker-owned during a library request.
// The audio adapter, FIFO, prepared recall mailbox and audio buffers stay internal.
struct MPControlStorage {
 MPStore store; MPLibraryNames names;
 MPProject currentProject, loadedProject, mergedProject;
 MPPattern editPattern=mpDefaultPattern();
};
