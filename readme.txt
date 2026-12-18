
This is the complete source code for Quake 2, version 3.19, buildable with
visual C++ 6.0.  The linux version should be buildable, but we haven't
tested it for the release.

The code is all licensed under the terms of the GPL (gnu public license).  
You should read the entire license, but the gist of it is that you can do 
anything you want with the code, including sell your new version.  The catch 
is that if you distribute new binary versions, you are required to make the 
entire source code available for free to everyone.

The primary intent of this release is for entertainment and educational 
purposes, but the GPL does allow commercial exploitation if you obey the 
full license.  If you want to do something commercial and you just can't bear 
to have your source changes released, we could still negotiate a separate 
license agreement (for $$$), but I would encourage you to just live with the 
GPL.

All of the Q2 data files remain copyrighted and licensed under the 
original terms, so you cannot redistribute data from the original game, but if 
you do a true total conversion, you can create a standalone game based on 
this code.

Thanks to Robert Duffy for doing the grunt work of building this release.

John Carmack
Id Software



Left 4 Quake

A Left 4 Dead-inspired cooperative survival mod for Quake 2.
Survive escalating waves of infected, including five special infected, with a team that can down and revive each other.

Author: Yarem Matias Oscanoa Ballardo

Features (personal deliverables)

1. Zombie spawning
- Waves of infected spawn out of the survivors' sight, 600-1200 units away.
- Each wave is bigger than the last, and scales with team size.
- A Boomer's bile calls an extra horde.
- Clearing a wave drops supplies next to every survivor and respawns dead teammates beside a living one.
- If every survivor is down or dead, the map restarts.

2. Ten weapon mods
| # | Quake weapon | L4D weapon | Change |
| 1 | Blaster | Dual Pistols | Two bolts per shot, infinite ammo |
| 2 | Shotgun | Auto Shotgun | 2x fire rate, lower damage per pellet |
| 3 | Super Shotgun | Chrome Shotgun | Tight spread, damage 10, more kick |
| 4 | Machinegun | SMG | 2x fire rate, damage 5, tight spread |
| 5 | Chaingun | M60 | Damage 12, uses half the ammo |
| 6 | Railgun | Hunting Rifle | Damage 80, faster cycle, zoom (Z or right click) |
| 7 | Grenade Launcher | Pipe Bomb Launcher | Grenades lure every infected in sight |
| 8 | Rocket Launcher | M79 | Damage radius 300, slower rocket and reload |
| 9 | Hyperblaster | Triple Minigun | Three rotating bolts, 3x ammo |
| 10 | BFG10K | Tank Buster | 300 damage, only 20 cells per shot |

The weapon's L4D name appears on screen when you switch to it.

3. Five usable items
Use with `use <name>`.
| Item | Effect |
| First Aid Kit | Heals 80% of missing health |
| Pain Pills | +50 temporary health that slowly decays |
| Adrenaline Shot | Half damage taken and double weapon speed for 15 s |
| Pipe Bomb | Thrown. Lures all infected in sight, then explodes |
| Molotov | Thrown. Shatters into a burning pool for 8 s |

4. Five special infected
| Infected | Ability |
| Smoker | Tongue drags a survivor to it and chokes them |
| Hunter | Leaps at a survivor and pounces for 20 damage |
| Boomer | Explodes on death: bile blinds nearby survivors and calls a horde |
| Charger | Rushes in a straight line, 30 damage and heavy knockback |
| Tank | 1500 HP, ground-pound slam. Appears every 5th wave |

5. Down state and team revive
- A fatal hit puts a survivor down: crawling only, no shooting, bleeding out over about 30 s.
- A teammate holds E within 80 units for 5 s to revive them. Both players see a progress message.
- If the bleed timer runs out, the survivor dies and returns when the wave is cleared.

Common deliverables
- Welcome text on spawn explains the goal and the key binds.
- Help screen: press F1.
- HUD: wave number, infected remaining, item counts, adrenaline timer, and a "YOU ARE DOWN" bleed-out display with a red screen tint.
- `l4d help` prints the full console command list.

Install
1. Install Quake 2 (the classic release).
2. Create the folder `<quake2>/l4d/`.
3. Copy `gamex86.dll` into it.

Play
```
quake2.exe +set game l4d +set coop 1 +set deathmatch 0 +set skill 1 +map base1
```
Controls:

| Key | Action |
| E (hold) | Revive a downed teammate |
| Z | Zoom (Hunting Rifle) |
| F1 | Help screen |
| TAB | Inventory (select and use items) |

Known limitations
- Reuses Quake 2 monsters and models, so there are no custom models.
- The Director state is not saved in save games. Waves restart after loading.
- Needs `coop 1`: Quake 2 does not spawn monsters in deathmatch.

Credits
Quake 2 source by id Software. Left 4 Dead is a trademark of Valve.
This is an unofficial fan project for educational use.
