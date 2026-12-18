/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include "g_local.h"

game_locals_t	game;
level_locals_t	level;
game_import_t	gi;
game_export_t	globals;
spawn_temp_t	st;

int	sm_meat_index;
int	snd_fry;
int meansOfDeath;

edict_t		*g_edicts;

cvar_t	*deathmatch;
cvar_t	*coop;
cvar_t	*dmflags;
cvar_t	*skill;
cvar_t	*fraglimit;
cvar_t	*timelimit;
cvar_t	*password;
cvar_t	*spectator_password;
cvar_t	*maxclients;
cvar_t	*maxspectators;
cvar_t	*maxentities;
cvar_t	*g_select_empty;
cvar_t	*dedicated;

cvar_t	*filterban;

cvar_t	*sv_maxvelocity;
cvar_t	*sv_gravity;

cvar_t	*sv_rollspeed;
cvar_t	*sv_rollangle;
cvar_t	*gun_x;
cvar_t	*gun_y;
cvar_t	*gun_z;

cvar_t	*run_pitch;
cvar_t	*run_roll;
cvar_t	*bob_up;
cvar_t	*bob_pitch;
cvar_t	*bob_roll;

cvar_t	*sv_cheats;

cvar_t	*flood_msgs;
cvar_t	*flood_persecond;
cvar_t	*flood_waitdelay;

cvar_t	*sv_maplist;

void SpawnEntities (char *mapname, char *entities, char *spawnpoint);
void ClientThink (edict_t *ent, usercmd_t *cmd);
qboolean ClientConnect (edict_t *ent, char *userinfo);
void ClientUserinfoChanged (edict_t *ent, char *userinfo);
void ClientDisconnect (edict_t *ent);
void ClientBegin (edict_t *ent);
void ClientCommand (edict_t *ent);
void RunEntity (edict_t *ent);
void WriteGame (char *filename, qboolean autosave);
void ReadGame (char *filename);
void WriteLevel (char *filename);
void ReadLevel (char *filename);
void InitGame (void);
void G_RunFrame (void);


//===================================================================


void ShutdownGame (void)
{
	gi.dprintf ("==== ShutdownGame ====\n");

	gi.FreeTags (TAG_LEVEL);
	gi.FreeTags (TAG_GAME);
}


/*
=================
GetGameAPI

Returns a pointer to the structure with all entry points
and global variables
=================
*/
game_export_t *GetGameAPI (game_import_t *import)
{
	gi = *import;

	globals.apiversion = GAME_API_VERSION;
	globals.Init = InitGame;
	globals.Shutdown = ShutdownGame;
	globals.SpawnEntities = SpawnEntities;

	globals.WriteGame = WriteGame;
	globals.ReadGame = ReadGame;
	globals.WriteLevel = WriteLevel;
	globals.ReadLevel = ReadLevel;

	globals.ClientThink = ClientThink;
	globals.ClientConnect = ClientConnect;
	globals.ClientUserinfoChanged = ClientUserinfoChanged;
	globals.ClientDisconnect = ClientDisconnect;
	globals.ClientBegin = ClientBegin;
	globals.ClientCommand = ClientCommand;

	globals.RunFrame = G_RunFrame;

	globals.ServerCommand = ServerCommand;

	globals.edict_size = sizeof(edict_t);

	return &globals;
}

#ifndef GAME_HARD_LINKED
// this is only here so the functions in q_shared.c and q_shwin.c can link
void Sys_Error (char *error, ...)
{
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	vsprintf (text, error, argptr);
	va_end (argptr);

	gi.error (ERR_FATAL, "%s", text);
}

void Com_Printf (char *msg, ...)
{
	va_list		argptr;
	char		text[1024];

	va_start (argptr, msg);
	vsprintf (text, msg, argptr);
	va_end (argptr);

	gi.dprintf ("%s", text);
}

#endif

//======================================================================


/*
=================
ClientEndServerFrames
=================
*/
void ClientEndServerFrames (void)
{
	int		i;
	edict_t	*ent;

	// calc the player views now that all pushing
	// and damage has been added
	for (i=0 ; i<maxclients->value ; i++)
	{
		ent = g_edicts + 1 + i;
		if (!ent->inuse || !ent->client)
			continue;
		ClientEndServerFrame (ent);
	}

}

/*
=================
CreateTargetChangeLevel

Returns the created target changelevel
=================
*/
edict_t *CreateTargetChangeLevel(char *map)
{
	edict_t *ent;

	ent = G_Spawn ();
	ent->classname = "target_changelevel";
	Com_sprintf(level.nextmap, sizeof(level.nextmap), "%s", map);
	ent->map = level.nextmap;
	return ent;
}

/*
=================
EndDMLevel

The timelimit or fraglimit has been exceeded
=================
*/
void EndDMLevel (void)
{
	edict_t		*ent;
	char *s, *t, *f;
	static const char *seps = " ,\n\r";

	// stay on same level flag
	if ((int)dmflags->value & DF_SAME_LEVEL)
	{
		BeginIntermission (CreateTargetChangeLevel (level.mapname) );
		return;
	}

	// see if it's in the map list
	if (*sv_maplist->string) {
		s = strdup(sv_maplist->string);
		f = NULL;
		t = strtok(s, seps);
		while (t != NULL) {
			if (Q_stricmp(t, level.mapname) == 0) {
				// it's in the list, go to the next one
				t = strtok(NULL, seps);
				if (t == NULL) { // end of list, go to first one
					if (f == NULL) // there isn't a first one, same level
						BeginIntermission (CreateTargetChangeLevel (level.mapname) );
					else
						BeginIntermission (CreateTargetChangeLevel (f) );
				} else
					BeginIntermission (CreateTargetChangeLevel (t) );
				free(s);
				return;
			}
			if (!f)
				f = t;
			t = strtok(NULL, seps);
		}
		free(s);
	}

	if (level.nextmap[0]) // go to a specific map
		BeginIntermission (CreateTargetChangeLevel (level.nextmap) );
	else {	// search for a changelevel
		ent = G_Find (NULL, FOFS(classname), "target_changelevel");
		if (!ent)
		{	// the map designer didn't include a changelevel,
			// so create a fake ent that goes back to the same level
			BeginIntermission (CreateTargetChangeLevel (level.mapname) );
			return;
		}
		BeginIntermission (ent);
	}
}

/*
=================
CheckDMRules
=================
*/
void CheckDMRules (void)
{
	int			i;
	gclient_t	*cl;

	if (level.intermissiontime)
		return;

	if (!deathmatch->value)
		return;

	if (timelimit->value)
	{
		if (level.time >= timelimit->value*60)
		{
			gi.bprintf (PRINT_HIGH, "Timelimit hit.\n");
			EndDMLevel ();
			return;
		}
	}

	if (fraglimit->value)
	{
		for (i=0 ; i<maxclients->value ; i++)
		{
			cl = game.clients + i;
			if (!g_edicts[i+1].inuse)
				continue;

			if (cl->resp.score >= fraglimit->value)
			{
				gi.bprintf (PRINT_HIGH, "Fraglimit hit.\n");
				EndDMLevel ();
				return;
			}
		}
	}
}


/*
=============
ExitLevel
=============
*/
void ExitLevel (void)
{
	int		i;
	edict_t	*ent;
	char	command [256];

	Com_sprintf (command, sizeof(command), "gamemap \"%s\"\n", level.changemap);
	gi.AddCommandString (command);
	level.changemap = NULL;
	level.exitintermission = 0;
	level.intermissiontime = 0;
	ClientEndServerFrames ();

	// clear some things before going to next level
	for (i=0 ; i<maxclients->value ; i++)
	{
		ent = g_edicts + 1 + i;
		if (!ent->inuse)
			continue;
		if (ent->health > ent->client->pers.max_health)
			ent->health = ent->client->pers.max_health;
	}

}

/*
================
G_RunFrame

Advances the world by 0.1 seconds
================
*/

// ====================== LEFT 4 QUAKE: DIRECTOR ======================
director_t director;

static char* zclass[L4D_NUMTYPES] = { NULL, "monster_infantry", "monster_parasite", "monster_mutant", "monster_gunner", "monster_berserk", "monster_tank" };
static int   zhealth[L4D_NUMTYPES] = { 0, 60, 90, 120, 50, 300, 1500 };
static char* zname[L4D_NUMTYPES] = { "", "Infected", "SMOKER", "HUNTER", "BOOMER", "CHARGER", "TANK" };

void L4D_DirectorInit(void)
{
	memset(&director, 0, sizeof(director));
	director.next_wave = level.time + 15;
	director.spawn_delay = 1.0;
	director.max_alive = 15;

	gi.modelindex("models/monsters/infantry/tris.md2");
	gi.modelindex("models/monsters/parasite/tris.md2");
	gi.modelindex("models/monsters/mutant/tris.md2");
	gi.modelindex("models/monsters/gunner/tris.md2");
	gi.modelindex("models/monsters/berserk/tris.md2");
	gi.modelindex("models/monsters/tank/tris.md2");

	PrecacheItem(FindItem("First Aid Kit"));
	PrecacheItem(FindItem("Pain Pills"));
	PrecacheItem(FindItem("Adrenaline Shot"));
	PrecacheItem(FindItem("Pipe Bomb"));
	PrecacheItem(FindItem("Molotov"));
}

static qboolean Director_FindSpot(edict_t* player, vec3_t out)
{
	int		i;
	vec3_t	ang, fwd, start, end, eye;
	vec3_t	mins = { -32, -32, -24 }, maxs = { 32, 32, 48 };
	trace_t	tr;

	for (i = 0; i < 20; i++)
	{
		VectorSet(ang, 0, random() * 360, 0);
		AngleVectors(ang, fwd, NULL, NULL);
		VectorMA(player->s.origin, 600 + random() * 600, fwd, start);
		start[2] += 64;
		VectorCopy(start, end);
		end[2] -= 300;

		tr = gi.trace(start, NULL, NULL, end, player, MASK_SOLID);
		if (tr.startsolid || tr.allsolid || tr.fraction == 1.0)
			continue;
		VectorCopy(tr.endpos, out);
		out[2] += 30;

		tr = gi.trace(out, mins, maxs, out, NULL, MASK_MONSTERSOLID);
		if (tr.startsolid || tr.allsolid)
			continue;

		VectorCopy(player->s.origin, eye);
		eye[2] += player->viewheight;
		tr = gi.trace(eye, NULL, NULL, out, player, MASK_OPAQUE);
		if (tr.fraction == 1.0)
			continue;
		return true;
	}
	return false;
}

static edict_t* Director_RandomSurvivor(void)
{
	int		i, n = 0, pick;
	edict_t* e;

	for (i = 1; i <= game.maxclients; i++)
	{
		e = &g_edicts[i];
		if (e->inuse && e->client->pers.connected && e->health > 0) n++;
	}
	if (!n) return NULL;
	pick = (int)(random() * n) % n;
	for (i = 1; i <= game.maxclients; i++)
	{
		e = &g_edicts[i];
		if (e->inuse && e->client->pers.connected && e->health > 0)
			if (pick-- == 0) return e;
	}
	return NULL;
}

static edict_t* Director_SpawnZombie(int type, vec3_t origin)
{
	edict_t* ent;

	memset(&st, 0, sizeof(st));
	ent = G_Spawn();
	ent->classname = zclass[type];
	VectorCopy(origin, ent->s.origin);
	ent->s.angles[YAW] = random() * 360;
	ED_CallSpawn(ent);
	if (!ent->inuse)
		return NULL;

	ent->health = ent->max_health = zhealth[type];
	ent->l4d_type = type;
	ent->l4d_spawn_time = level.time;

	switch (type)
	{
	case L4D_SMOKER:	ent->s.effects |= EF_COLOR_SHELL; ent->s.renderfx |= RF_SHELL_GREEN; break;
	case L4D_HUNTER:	ent->s.effects |= EF_COLOR_SHELL; ent->s.renderfx |= RF_SHELL_BLUE; break;
	case L4D_BOOMER:	ent->s.effects |= EF_COLOR_SHELL; ent->s.renderfx |= (RF_SHELL_RED | RF_SHELL_GREEN); break;
	case L4D_CHARGER:	ent->s.effects |= EF_COLOR_SHELL; ent->s.renderfx |= RF_SHELL_RED; break;
	case L4D_TANK:		ent->s.effects |= EF_COLOR_SHELL; ent->s.renderfx |= (RF_SHELL_RED | RF_SHELL_BLUE); break;
	}

	if (type >= L4D_SMOKER)
		gi.bprintf(PRINT_HIGH, "A %s has appeared!\n", zname[type]);
	return ent;
}

static int Director_PickType(void)
{
	if (director.wave % 5 == 0 && !director.tank_spawned)
	{
		director.tank_spawned = true;
		return L4D_TANK;
	}
	if (director.wave >= 2 && random() < 0.18)
	//if (random() < 0.5)
		return L4D_SMOKER + (int)(random() * 3.99);
	return L4D_COMMON;
}

static void Director_DropItem(edict_t* near_ent)
{
	static char* names[] = { "item_l4d_medkit", "item_l4d_pills", "item_l4d_adrenaline", "item_l4d_pipebomb", "item_l4d_molotov" };
	edict_t* it;

	memset(&st, 0, sizeof(st));
	it = G_Spawn();
	it->classname = names[(int)(random() * 4.99)];
	VectorCopy(near_ent->s.origin, it->s.origin);
	it->s.origin[0] += crandom() * 80;
	it->s.origin[1] += crandom() * 80;
	it->s.origin[2] += 16;
	ED_CallSpawn(it);
}

static void Director_Respawn(edict_t* dead)
{
	int		i;
	edict_t* buddy;
	vec3_t	ang, fwd, spot;
	trace_t	tr;

	buddy = Director_RandomSurvivor();
	respawn(dead);
	if (!buddy) return;

	for (i = 0; i < 8; i++)
	{
		VectorSet(ang, 0, i * 45, 0);
		AngleVectors(ang, fwd, NULL, NULL);
		VectorMA(buddy->s.origin, 64, fwd, spot);
		tr = gi.trace(spot, dead->mins, dead->maxs, spot, NULL, MASK_PLAYERSOLID);
		if (!tr.startsolid && !tr.allsolid)
			break;
	}
	if (i == 8) return;

	VectorCopy(spot, dead->s.origin);
	VectorCopy(spot, dead->s.old_origin);
	VectorClear(dead->velocity);
	dead->client->ps.pmove.pm_time = 14;
	dead->client->ps.pmove.pm_flags |= PMF_TIME_TELEPORT;
	gi.linkentity(dead);
}

void L4D_DirectorFrame(void)
{
	int		i, players = 0, standing = 0, used = 0;
	edict_t* e, * target;
	vec3_t	spot;

	if (!coop->value || level.intermissiontime) return;

	for (i = 1; i <= game.maxclients; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse || !e->client->pers.connected) continue;
		players++;
		if (e->health > 0 && !e->client->downed) standing++;
	}
	if (!players) return;

	director.alive = 0;
	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse) continue;
		used++;
		if (e->l4d_type && e->health > 0 && (e->svflags & SVF_MONSTER))
			director.alive++;
	}

	if (!director.in_wave)
	{
		if (level.time >= director.next_wave)
		{
			director.wave++;
			director.to_spawn = 8 + director.wave * 4 + (players - 1) * 3;	// scales with team size
			director.tank_spawned = false;
			director.in_wave = true;
			gi.bprintf(PRINT_HIGH, "=== WAVE %d INCOMING ===\n", director.wave);
			for (i = 1; i <= game.maxclients; i++)
			{
				e = &g_edicts[i];
				if (e->inuse && e->client->pers.connected)
					gi.centerprintf(e, "WAVE %d\n\n%d infected incoming", director.wave, director.to_spawn);
			}
		}
	}
	else
	{
		if ((director.to_spawn + director.horde) > 0 && director.alive < director.max_alive
			&& used < game.maxentities - 40 && level.time >= director.next_spawn)
		{
			target = Director_RandomSurvivor();
			if (target && Director_FindSpot(target, spot))
			{
				if (director.horde > 0)
				{
					Director_SpawnZombie(L4D_COMMON, spot);
					director.horde--;
				}
				else
				{
					Director_SpawnZombie(Director_PickType(), spot);
					director.to_spawn--;
				}
			}
			director.next_spawn = level.time + (director.horde > 0 ? director.spawn_delay * 0.3 : director.spawn_delay);
		}

		if (!director.to_spawn && !director.horde && !director.alive)
		{
			director.in_wave = false;
			director.next_wave = level.time + 15;
			gi.bprintf(PRINT_HIGH, "Wave cleared! Supplies dropped. Next wave in 15 seconds.\n");

			for (i = 1; i <= game.maxclients; i++)
			{
				e = &g_edicts[i];
				if (!e->inuse || !e->client->pers.connected) continue;
				if (e->deadflag)
					Director_Respawn(e);
				else
					Director_DropItem(e);
			}
		}
	}

	// everyone down or dead: restart the map
	if (!standing && !director.demo)
	{
		if (!director.gameover_time)
		{
			director.gameover_time = level.time + 5;
			gi.bprintf(PRINT_HIGH, "The survivors have been wiped out...\n");
		}
		else if (level.time > director.gameover_time)
		{
			char cmd[MAX_QPATH + 16];

			Com_sprintf(cmd, sizeof(cmd), "gamemap \"%s\"\n", level.mapname);
			gi.AddCommandString(cmd);
			director.gameover_time = level.time + 1000;		// don't queue it twice
		}
	}
	else
		director.gameover_time = 0;
}

// ====================== LEFT 4 QUAKE: SPECIAL INFECTED ======================

// damages only players, so zombies never hurt each other
static void L4D_PlayerBlast(edict_t* src, float radius, int damage, int kick, float lift)
{
	int		i;
	edict_t* p;
	vec3_t	d;

	for (i = 1; i <= game.maxclients; i++)
	{
		p = &g_edicts[i];
		if (!p->inuse || !p->client || p->health <= 0) continue;
		VectorSubtract(p->s.origin, src->s.origin, d);
		if (VectorLength(d) > radius) continue;
		VectorNormalize(d);
		T_Damage(p, src, src, d, p->s.origin, vec3_origin, damage, kick, 0, MOD_UNKNOWN);
		if (lift)
		{
			p->groundentity = NULL;
			p->velocity[2] += lift;
		}
	}
}

static void L4D_AcquireTarget(edict_t* self)
{
	edict_t* t;

	if (self->enemy && self->enemy->inuse && self->enemy->health > 0)
		return;						// also keeps a pipe bomb as the target
	t = Director_RandomSurvivor();
	if (t)
	{
		self->enemy = t;
		FoundTarget(self);
	}
}

// HUNTER: leaps at the target and pounces for 20
static void Hunter_Think(edict_t* self, float dist, vec3_t dir)
{
	if (level.time < self->l4d_ability_end)		// airborne
	{
		if (dist < 70)
		{
			T_Damage(self->enemy, self, self, dir, self->enemy->s.origin, vec3_origin, 20, 100, 0, MOD_UNKNOWN);
			self->l4d_ability_end = 0;
		}
		return;
	}
	if (level.time < self->l4d_next_ability || !self->groundentity) return;
	if (dist < 250 || dist > 700 || !visible(self, self->enemy)) return;

	VectorScale(dir, 700, self->velocity);
	self->velocity[2] = 250;
	self->groundentity = NULL;
	self->l4d_ability_end = level.time + 1.0;
	self->l4d_next_ability = level.time + 4;
}

// SMOKER: tongue drags the survivor in, then chokes them
static void Smoker_Think(edict_t* self, float dist, vec3_t dir)
{
	vec3_t start, end, pull;

	if (!self->enemy->client) return;

	if (level.time < self->l4d_ability_end)		// tongue active
	{
		VectorSubtract(self->s.origin, self->enemy->s.origin, pull);
		VectorNormalize(pull);
		if (dist > 90)
		{
			VectorScale(pull, 250, self->enemy->velocity);
			self->enemy->velocity[2] += 20;
		}
		else if (level.framenum % 5 == 0)		// choke every 0.5s
			T_Damage(self->enemy, self, self, pull, self->enemy->s.origin, vec3_origin, 3, 0, DAMAGE_NO_ARMOR, MOD_UNKNOWN);

		VectorCopy(self->s.origin, start);
		VectorCopy(self->enemy->s.origin, end);
		gi.WriteByte(svc_temp_entity);
		gi.WriteByte(TE_PARASITE_ATTACK);
		gi.WriteShort(self - g_edicts);
		gi.WritePosition(start);
		gi.WritePosition(end);
		gi.multicast(start, MULTICAST_PVS);
		return;
	}
	if (level.time >= self->l4d_next_ability && dist < 700 && visible(self, self->enemy))
	{
		self->l4d_ability_end = level.time + 3;
		self->l4d_next_ability = level.time + 10;
	}
}

// CHARGER: straight-line rush, slams for 30 and knocks back
static void Charger_Think(edict_t* self, float dist, vec3_t dir)
{
	vec3_t flat;

	VectorCopy(dir, flat);
	flat[2] = 0;
	if (level.time < self->l4d_ability_end)
	{
		VectorScale(flat, 800, self->velocity);
		if (dist < 70)
		{
			T_Damage(self->enemy, self, self, flat, self->enemy->s.origin, vec3_origin, 30, 400, 0, MOD_UNKNOWN);
			self->l4d_ability_end = 0;
		}
		return;
	}
	if (level.time >= self->l4d_next_ability && dist > 300 && dist < 900 && visible(self, self->enemy))
	{
		self->l4d_ability_end = level.time + 1.2;
		self->l4d_next_ability = level.time + 7;
	}
}

// TANK: ground pound
static void Tank_Think(edict_t* self, float dist)
{
	if (level.time < self->l4d_next_ability || dist > 250) return;
	self->l4d_next_ability = level.time + 8;

	L4D_PlayerBlast(self, 300, 40, 300, 300);
	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_ROCKET_EXPLOSION);
	gi.WritePosition(self->s.origin);
	gi.multicast(self->s.origin, MULTICAST_PHS);
}

// BOOMER: pops when killed, bile blinds nearby survivors and calls a horde
static void Boomer_Explode(edict_t* self)
{
	int		i;
	edict_t* p;
	vec3_t	d;

	self->l4d_exploded = true;
	L4D_PlayerBlast(self, 200, 15, 100, 0);
	gi.WriteByte(svc_temp_entity);
	gi.WriteByte(TE_EXPLOSION1);
	gi.WritePosition(self->s.origin);
	gi.multicast(self->s.origin, MULTICAST_PVS);

	for (i = 1; i <= game.maxclients; i++)
	{
		p = &g_edicts[i];
		if (!p->inuse || !p->client || p->health <= 0) continue;
		VectorSubtract(p->s.origin, self->s.origin, d);
		if (VectorLength(d) < 250)
		{
			p->client->bile_end = level.time + 8;
			director.horde += 10;
			gi.centerprintf(p, "You are covered in bile!\nA horde is coming!");
		}
	}
}

void L4D_SpecialThink(edict_t* self)
{
	vec3_t	dir;
	float	dist;

	if (self->l4d_type == L4D_BOOMER && self->health <= 0 && !self->l4d_exploded)
	{
		Boomer_Explode(self);
		return;
	}
	if (self->health <= 0 || self->deadflag)
	{
		self->s.effects &= ~EF_COLOR_SHELL;
		self->s.renderfx &= ~(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE);

		if (!self->l4d_free_time)
			self->l4d_free_time = level.time + 10;
		else if (level.time > self->l4d_free_time)
			G_FreeEdict(self);
		return;
	}
	if (level.time < self->l4d_spawn_time + 0.3) return;

	L4D_AcquireTarget(self);
	if (!self->enemy || !self->enemy->inuse) return;

	VectorSubtract(self->enemy->s.origin, self->s.origin, dir);
	dist = VectorNormalize(dir);

	switch (self->l4d_type)
	{
	case L4D_HUNTER:	Hunter_Think(self, dist, dir);  break;
	case L4D_SMOKER:	Smoker_Think(self, dist, dir);  break;
	case L4D_CHARGER:	Charger_Think(self, dist, dir); break;
	case L4D_TANK:		Tank_Think(self, dist);         break;
	}
}

static int L4D_TypeFromName(char* s)
{
	if (!Q_stricmp(s, "common") || !Q_stricmp(s, "zombie")) return L4D_COMMON;
	if (!Q_stricmp(s, "smoker"))	return L4D_SMOKER;
	if (!Q_stricmp(s, "hunter"))	return L4D_HUNTER;
	if (!Q_stricmp(s, "boomer"))	return L4D_BOOMER;
	if (!Q_stricmp(s, "charger"))	return L4D_CHARGER;
	if (!Q_stricmp(s, "tank"))		return L4D_TANK;
	return L4D_NONE;
}

static qboolean L4D_SpawnSpot(edict_t* ent, float yaw_off, float dist, vec3_t out)
{
	vec3_t	ang, fwd, goal;
	vec3_t	mins = { -32, -32, -24 }, maxs = { 32, 32, 32 };
	vec3_t	bigmaxs = { 32, 32, 72 };
	trace_t	tr;

	VectorCopy(ent->client->v_angle, ang);
	ang[PITCH] = 0;
	ang[YAW] += yaw_off;
	AngleVectors(ang, fwd, NULL, NULL);
	VectorMA(ent->s.origin, dist, fwd, goal);

	tr = gi.trace(ent->s.origin, mins, maxs, goal, ent, MASK_SOLID);
	if (tr.startsolid || tr.fraction * dist < 120)
		return false;				// a wall is too close
	VectorCopy(tr.endpos, out);
	out[2] += 4;

	tr = gi.trace(out, mins, bigmaxs, out, NULL, MASK_MONSTERSOLID);
	return !(tr.startsolid || tr.allsolid);
}

static qboolean L4D_SpawnInFront(edict_t* ent, int type, float yaw_off)
{
	vec3_t	spot;
	float	dist;

	for (dist = 350; dist >= 150; dist -= 100)
		if (L4D_SpawnSpot(ent, yaw_off, dist, spot))
			return Director_SpawnZombie(type, spot) != NULL;
	return false;
}

static void L4D_ClearZombies(void)
{
	int		i;
	edict_t* e;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (e->inuse && e->l4d_type && (e->svflags & SVF_MONSTER) && e->health > 0)
			G_FreeEdict(e);
	}
}

static void L4D_Usage(edict_t* ent)
{
	gi.cprintf(ent, PRINT_HIGH,
		"LEFT 4 QUAKE console commands:\n"
		"  l4d spawn <type|all> [n]   common smoker hunter boomer charger tank\n"
		"  l4d horde [n]              queue n extra common infected\n"
		"  l4d wave [n]               next wave (or jump to wave n)\n"
		"  l4d fast / normal          fast or normal spawn rate\n"
		"  l4d rate <sec>             seconds between spawns\n"
		"  l4d max <n>                max living infected\n"
		"  l4d clear                  remove all living infected\n"
		"  l4d give                   4 of every item\n"
		"  l4d down / revive          down or revive yourself\n"
		"  l4d demo                   toggle: no restart when all are down\n");
}

void L4D_Command(edict_t* ent)
{
	static char* itemnames[] = { "First Aid Kit", "Pain Pills", "Adrenaline Shot", "Pipe Bomb", "Molotov" };
	char* sub = gi.argv(1);
	char* arg = gi.argv(2);
	int		i, n, type;
	float	step;
	gitem_t* it;

	if (!coop->value)
	{
		gi.cprintf(ent, PRINT_HIGH, "l4d commands need coop 1\n");
		return;
	}
	if (ent->deadflag)
		return;

	if (!Q_stricmp(sub, "spawn"))
	{
		n = atoi(gi.argv(3));
		if (n < 1) n = 1;
		if (n > 10) n = 10;

		if (!Q_stricmp(arg, "all"))
		{
			for (type = L4D_COMMON; type < L4D_NUMTYPES; type++)
				L4D_SpawnInFront(ent, type, (type - 3.5) * 30);
		}
		else if ((type = L4D_TypeFromName(arg)) != L4D_NONE)
		{
			step = (n > 1) ? 120.0 / (n - 1) : 0;
			for (i = 0; i < n; i++)
				L4D_SpawnInFront(ent, type, (n > 1) ? (-60 + i * step) : 0);
		}
		else
			L4D_Usage(ent);
	}
	else if (!Q_stricmp(sub, "wave"))
	{
		n = atoi(arg);
		if (n < 1) n = director.wave + 1;
		L4D_ClearZombies();
		director.wave = n - 1;
		director.to_spawn = 0;
		director.horde = 0;
		director.in_wave = false;
		director.next_wave = level.time;
	}
	else if (!Q_stricmp(sub, "horde"))
	{
		n = atoi(arg);
		if (n < 1) n = 20;
		if (n > 100) n = 100;
		director.horde += n;
		director.in_wave = true;
		gi.bprintf(PRINT_HIGH, "A HORDE is coming!\n");
	}
	else if (!Q_stricmp(sub, "fast"))
	{
		director.spawn_delay = 0.2;
		director.max_alive = 40;
	}
	else if (!Q_stricmp(sub, "normal"))
	{
		director.spawn_delay = 1.0;
		director.max_alive = 15;
	}
	else if (!Q_stricmp(sub, "rate"))
	{
		director.spawn_delay = atof(arg);
		if (director.spawn_delay < 0.1) director.spawn_delay = 0.1;
	}
	else if (!Q_stricmp(sub, "max"))
	{
		director.max_alive = atoi(arg);
		if (director.max_alive < 1) director.max_alive = 1;
		if (director.max_alive > 60) director.max_alive = 60;
	}
	else if (!Q_stricmp(sub, "clear"))
	{
		L4D_ClearZombies();
		director.to_spawn = 0;
		director.horde = 0;
	}
	else if (!Q_stricmp(sub, "give"))
	{
		for (i = 0; i < 5; i++)
		{
			it = FindItem(itemnames[i]);
			if (it)
				ent->client->pers.inventory[ITEM_INDEX(it)] = 4;
		}
	}
	else if (!Q_stricmp(sub, "down"))
		L4D_PlayerDown(ent);
	else if (!Q_stricmp(sub, "revive"))
	{
		ent->client->downed = false;
		if (ent->health < 50)
			ent->health = 50;
	}
	else if (!Q_stricmp(sub, "demo"))
	{
		director.demo = !director.demo;
		gi.cprintf(ent, PRINT_HIGH, "demo mode %s\n", director.demo ? "ON" : "OFF");
	}
	else
		L4D_Usage(ent);
}

void G_RunFrame (void)
{
	int		i;
	edict_t	*ent;

	level.framenum++;
	level.time = level.framenum*FRAMETIME;

	// choose a client for monsters to target this frame
	AI_SetSightClient ();

	// exit intermissions

	if (level.exitintermission)
	{
		ExitLevel ();
		return;
	}

	//
	// treat each object in turn
	// even the world gets a chance to think
	//
	ent = &g_edicts[0];
	for (i=0 ; i<globals.num_edicts ; i++, ent++)
	{
		if (!ent->inuse)
			continue;

		level.current_entity = ent;

		VectorCopy (ent->s.origin, ent->s.old_origin);

		// if the ground entity moved, make sure we are still on it
		if ((ent->groundentity) && (ent->groundentity->linkcount != ent->groundentity_linkcount))
		{
			ent->groundentity = NULL;
			if ( !(ent->flags & (FL_SWIM|FL_FLY)) && (ent->svflags & SVF_MONSTER) )
			{
				M_CheckGround (ent);
			}
		}

		if (i > 0 && i <= maxclients->value)
		{
			ClientBeginServerFrame (ent);
			continue;
		}

		if (ent->l4d_type) 
		{
			L4D_SpecialThink (ent);
			if (!ent->inuse)
				continue;
		}

		G_RunEntity (ent);
	}

	// see if it is time to end a deathmatch
	CheckDMRules ();

	L4D_DirectorFrame ();
	// build the playerstate_t structures for all players
	ClientEndServerFrames ();
}