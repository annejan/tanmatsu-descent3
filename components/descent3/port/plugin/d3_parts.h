// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the time of a game frame goes. One part is current at any time;
// D3Part makes another part current until the end of its scope. So the parts
// never overlap and their sum is the frame.
#pragma once
#include <stdint.h>
enum {
  P_OTHER,   // what no other part claims, scripts and events among it
  P_AI,      // AIFrameAll, ambient life
  P_OBJECTS, // ObjDoFrameAll: physics, collisions, weapons, scripts of objects
  P_MUSIC,   // the music's sequencer and its streams
  P_MIXER,   // the sound mixer
  P_RENDER,  // the picture, except the parts below
  P_VISIBLE, // BuildRoomList: which rooms are in sight
  P_ROOMS,   // faces of rooms: lighting, clipping, hand-over to the renderer
  P_TERRAIN, // the terrain, same
  P_MODELS,  // objects and effects, same
  P_HUD,     // cockpit and texts
  P_CARD,    // reads, seeks and opens on the card, wherever they come from
  P_COUNT
};
int d3_part(int part); // returns the part that was current
#include <stdint.h>
uint32_t d3_ticks(); // of the processor
float d3_ticks_per_us();
long d3_game_frame();
struct D3Part {
  int old;
  explicit D3Part(int part) : old(d3_part(part)) {}
  ~D3Part() { d3_part(old); }
};
struct D3NullStats {
  unsigned polys, verts, drawn, outside, binds, lines, flips;
};
extern D3NullStats d3_null;
extern "C" void d3_io_begin(char mark);
extern "C" void d3_io_end(uint32_t bytes);
