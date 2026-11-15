/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_PERMANENT_H
#define CP_SCREEN_PERMANENT_H
#include "screen-resource.h"
/* Explicit user navigation: take=1 takes main screen for native UI at priority
 * 500, takeConstraint 500, borrowConstraint 100 (temporary phone interactions
 * remain possible). take=0 sends Untake with no borrow ID or constraints.
 * No camera/call priority is implied. Same serialized, disjoint storage and
 * event queue contract as screen-transfer; output CSeq is zero on WAIT/error.
 * Neither queueing nor acknowledgment changes current/permanent ownership.
 * Only authenticated modesChanged drives video/input. No automatic retries. */
uint32_t cp_screen_permanent(CP_SCREEN_RESOURCE*,uint32_t take,uint32_t now,uint32_t*sequence);
#endif
