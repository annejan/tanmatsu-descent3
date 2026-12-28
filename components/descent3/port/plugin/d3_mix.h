// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The sound of a game frame. With D3_MIX=1 the game only moves the sounds on and core 1 adds them up, between two bands
// of the picture. What the game sees of its sounds is the same in both ways.
#pragma once
#include <stdint.h>

void d3_mix_frame(int blocks); // the sound of blocks x 16 ms
int d3_mix_blocks();           // the play build: how many blocks the speaker lacks
void d3_mix_menu();            // the play build: sound while no game frame runs
void d3_mix_more();            // the play build: within a picture, after a read of the card, when the speaker has little left
void d3_mix_help();            // from the drawing: does the sum if one waits and nobody has begun it
void d3_mix_finish();          // the sum of this frame is done
uint32_t d3_mix_us();          // what the last sum took, 0 when this core did it with the game
uint32_t d3_mix_hash();        // of all the sound so far, for a comparison of the two ways (PC only)
