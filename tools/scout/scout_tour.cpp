// Scout tour for Descent 3 (tanmatsu-descent3). Not for a port.
// D3SCOUT_TOUR=k: after the level's opening cinematic, put the player at view points all over the
// level, k game frames at each one:
//   per portal of every room: at the room's path point looking at the portal, and at the portal
//   looking at the room's path point; then outside, over the terrain on a grid, four directions.
// Each move is written to the log as "T gframe kind room portal".
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "scout.h"
#include "config.h"
#include "gamecinematics.h"
#include "object.h"
#include "player.h"
#include "room.h"
#include "terrain.h"
#include "vecmat.h"

struct View {
  vector pos, dir;
  int roomnum, kind, a, b;
};
static std::vector<View> views;
extern FILE *scout_log_file();

static void build() {
  for (int r = 0; r <= Highest_room_index; r++) {
    room *rp = &Rooms[r];
    if (!rp->used)
      continue;
    for (int p = 0; p < rp->num_portals; p++) {
      vector pc = rp->portals[p].path_pnt, rc = rp->path_pnt;
      vector d = pc - rc;
      if (vm_GetMagnitude(&d) < 0.5f)
        continue;
      if (!(rp->flags & RF_EXTERNAL))
        views.push_back({rc, d, r, 0, r, p});
      vector back = rc - pc;
      vector inpos = pc + back * 0.25f;
      views.push_back({inpos, back, r, 1, r, p});
    }
  }
  // terrain: every 16th cell that the level uses (not flat default height everywhere: take all)
  for (int z = 8; z < TERRAIN_DEPTH; z += 16)
    for (int x = 8; x < TERRAIN_WIDTH; x += 16) {
      vector pos;
      pos.x() = x * TERRAIN_SIZE;
      pos.z() = z * TERRAIN_SIZE;
      pos.y() = 0;
      pos.y() = GetTerrainGroundPoint(&pos) + 15.0f;
      int rn = GetTerrainRoomFromPos(&pos);
      static const float dx[4] = {1, 0, -1, 0}, dz[4] = {0, 1, 0, -1};
      for (int k = 0; k < 4; k++) {
        vector d;
        d.x() = dx[k];
        d.y() = 0;
        d.z() = dz[k];
        views.push_back({pos, d, rn, 2, x, z});
      }
    }
}

void scout_tour_step(long game_frame) {
  static int per = -1;
  static long start = -1;
  if (game_frame == 0) {
    if (const char *d = getenv("D3SCOUT_DETAIL")) // 0 low, 1 medium, 2 high, 3 very high
      ConfigSetDetailLevel(atoi(d));
    if (FILE *f = scout_log_file())
      fprintf(f, "# detail: terrain %.0f cells, specular %d, dynamic light %d, mirrors %d, fog %d, coronas %d, "
                 "procedurals %d, halos %d, scorches %d, object complexity %d\n",
              Detail_settings.Terrain_render_distance / TERRAIN_SIZE, Detail_settings.Specular_lighting,
              Detail_settings.Dynamic_lighting, Detail_settings.Mirrored_surfaces, Detail_settings.Fog_enabled,
              Detail_settings.Coronas_enabled, Detail_settings.Procedurals_enabled, Detail_settings.Powerup_halos,
              Detail_settings.Scorches_enabled, Detail_settings.Object_complexity);
  }
  if (per < 0) {
    const char *t = getenv("D3SCOUT_TOUR");
    per = t ? atoi(t) : 0;
  }
  if (per <= 0 || !Player_object)
    return;
  if (start < 0) {
    if (Cinematic_inuse || game_frame < 30)
      return;
    start = game_frame;
    build();
    if (const char *st = getenv("D3SCOUT_TOUR_STRIDE")) { // keep every n-th view
      int n = atoi(st);
      std::vector<View> keep;
      for (size_t i = 0; n > 1 && i < views.size(); i += n)
        keep.push_back(views[i]);
      if (n > 1)
        views.swap(keep);
    }
    Players[Player_num].flags |= PLAYER_FLAGS_INVULNERABLE;
    if (FILE *f = scout_log_file())
      fprintf(f, "# tour: %zu views, starts at game frame %ld, %d frames each\n", views.size(), start, per);
  }
  long i = (game_frame - start) / per;
  if (i >= (long)views.size()) {
    if ((game_frame - start) % per == 0 && i == (long)views.size())
      if (FILE *f = scout_log_file())
        fprintf(f, "# tour done at game frame %ld\n", game_frame);
    if (getenv("D3SCOUT_TOUR_EXIT"))
      scout_exit();
    return;
  }
  View &v = views[i];
  matrix m;
  vector d = v.dir;
  vm_NormalizeVector(&d);
  vm_VectorToMatrix(&m, &d, nullptr, nullptr);
  ObjSetPos(Player_object, &v.pos, v.roomnum, &m, false);
  Player_object->movement_type = MT_NONE; // no physics: a view point may be a little outside its room
  Player_object->mtype.phys_info.velocity = vector{};
  Player_object->mtype.phys_info.rotvel = vector{};
  if ((game_frame - start) % per == 0)
    if (FILE *f = scout_log_file())
      fprintf(f, "T %ld %d %d %d\n", game_frame, v.kind, v.a, v.b);
}
