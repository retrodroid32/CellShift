// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stdbool.h>
struct cell;
void panel_start(int error,int ppb);
int panel_poll(void);
void panel_begin(bool test, bool dual);
void panel_end(const struct cell *cells,int n,int ppb);
void panel_pll(void);
void panel_test_report(int n,int bad,int noise);
bool panel_point(int khz,int done,int total,int n,int skipped);
void panel_summary(int skips);
