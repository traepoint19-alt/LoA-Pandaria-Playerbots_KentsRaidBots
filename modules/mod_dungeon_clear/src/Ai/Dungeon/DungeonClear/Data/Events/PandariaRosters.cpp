/*
 * This file is part of the Pandaria port of mod-dungeon-clear, released under
 * GNU AGPL v3 license, like the rest of the module.
 */

#include "DcPandariaCompat.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"

// Roster patches for the Cataclysm and Mists of Pandaria 5-player dungeons
// (and the Cataclysm rebuilds of Shadowfang Keep and the Deadmines).
//
// On 5.4.8 these dungeons' DungeonEncounter.dbc rows are numbered in roughly
// alphabetical order, not in the order the doors open (Halls of Origination
// lists Ammunae first, Blackrock Caverns lists Obsidius, the last boss, first).
// The clear walks bosses in encounter-index order, so without a patch the tank
// heads for a boss behind a closed door and the run stalls. `reorder` puts the
// bosses on their real path while leaving every kill-bit untouched.
//
// A few bosses only appear during an event and have no spawn row
// (Yan-Zhu, Liu Flameheart, Commander Vo'jak, Helix Gearbreaker). They are
// added with MakeBossWithBit at the place where they appear, so the tank walks
// there, the event starts, and the encounter bit completes them.
//
// Entries and coordinates were read from Kent's server database (world DB
// export, December 2026).
void RegisterPandariaRosters(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;

    // --- Shadowfang Keep (33), Cataclysm version -------------------------
    // DBC: Ashbury 0, Silverlaine 1, Springvale 2, Godfrey 3, Walden 4.
    // Godfrey is the last boss, after Walden.
    {
        BossRosterPatch p;
        p.mapId = 33;
        p.reorder = { {46962, 1}, {3887, 2}, {4278, 3}, {46963, 4}, {46964, 5} };
        t.push_back(std::move(p));
    }

    // --- The Deadmines (36), Cataclysm version ---------------------------
    // DBC: Cookie 0, Ripsnarl 1, Foe Reaper 2, Glubtok 3, Helix 4, Vanessa 5
    // (heroic). The real path is Glubtok, Helix, Foe Reaper, Ripsnarl, Cookie,
    // Vanessa. Helix's credit entry (47296) rides the Lumbering Oaf and has no
    // spawn row; the name match picks up 49674 instead, the Helix of Vanessa's
    // heroic nightmare, so drop that one and anchor 47296 in the Mast Room.
    {
        BossRosterPatch p;
        p.mapId = 36;
        p.remove = { 49674 };
        p.add = {
            MakeBossWithBit(47296, 36, "Helix Gearbreaker", -289.453f, -513.009f, 49.6785f,
                            /*encounterIndex*/ 4, /*orderOverride*/ 2),
        };
        p.reorder = { {47162, 1}, {43778, 3}, {47626, 4}, {47739, 5}, {49541, 6} };
        t.push_back(std::move(p));
    }

    // --- Throne of the Tides (643) ---------------------------------------
    // Naz'jar has two entries: 39959 is the intro copy at the entrance, 40586
    // the boss. Path: Naz'jar, Ulthok, Ghur'sha, Ozumat. Ozumat (44566) cannot
    // be attacked: the fight starts when a player talks to Neptulon, so it
    // stays on the list but is passed over.
    {
        BossRosterPatch p;
        p.mapId = 643;
        p.remove = { 39959 };
        p.reorder = { {40586, 1}, {40765, 2}, {40788, 3}, {44566, 4} };
        p.skipByDesign = { 44566 };
        t.push_back(std::move(p));
    }

    // --- Halls of Origination (644) --------------------------------------
    // DBC is alphabetical. Path: Anhuur, Ptah, Anraphet, then the four wings
    // (Isiset, Ammunae, Setesh, Rajh).
    {
        BossRosterPatch p;
        p.mapId = 644;
        p.reorder = { {39425, 1}, {39428, 2}, {39788, 3}, {39587, 4}, {39731, 5},
                      {39732, 6}, {39378, 7} };
        t.push_back(std::move(p));
    }

    // --- Blackrock Caverns (645) -----------------------------------------
    // Path: Rom'ogg, Corla, Karsh, Beauty, Obsidius.
    {
        BossRosterPatch p;
        p.mapId = 645;
        p.reorder = { {39665, 1}, {39679, 2}, {39698, 3}, {39700, 4}, {39705, 5} };
        t.push_back(std::move(p));
    }

    // --- The Vortex Pinnacle (657) ---------------------------------------
    // Path: Ertan, Altairus, Asaad.
    {
        BossRosterPatch p;
        p.mapId = 657;
        p.reorder = { {43878, 1}, {43873, 2}, {43875, 3} };
        t.push_back(std::move(p));
    }

    // --- Grim Batol (670) ------------------------------------------------
    // Path: Umbriss, Throngus, Drahga, Erudax.
    {
        BossRosterPatch p;
        p.mapId = 670;
        p.reorder = { {39625, 1}, {40177, 2}, {40319, 3}, {40484, 4} };
        t.push_back(std::move(p));
    }

    // --- The Stonecore (725) ---------------------------------------------
    // Path: Corborus, Slabhide, Ozruk, Azil.
    {
        BossRosterPatch p;
        p.mapId = 725;
        p.reorder = { {43438, 1}, {43214, 2}, {42188, 3}, {42333, 4} };
        t.push_back(std::move(p));
    }

    // --- Lost City of the Tol'vir (755) ----------------------------------
    // Path: Husam, Lockmaw, Barim, Siamat (Siamat's platform needs the others).
    {
        BossRosterPatch p;
        p.mapId = 755;
        p.reorder = { {44577, 1}, {43614, 2}, {43612, 3}, {44819, 4} };
        t.push_back(std::move(p));
    }

    // --- Temple of the Jade Serpent (960) --------------------------------
    // DBC: Sha of Doubt 0, Liu Flameheart 1, Lorewalker Stonestep 2, Wise
    // Mari 3. Path: Wise Mari, Lorewalker Stonestep, Liu Flameheart, Sha.
    // Stonestep (56843) is friendly; his encounter starts when the Corrupted
    // Scroll beside him (57080) is attacked, so the scroll is the anchor and
    // the Stonestep bit completes it. Liu Flameheart (56732) appears in the
    // courtyard of the Serpent Warriors once the first two are done.
    {
        BossRosterPatch p;
        p.mapId = 960;
        p.remove = { 56843 };
        p.add = {
            MakeBossWithBit(57080, 960, "Lorewalker Stonestep (Corrupted Scroll)",
                            846.2f, -2455.7f, 175.0f, /*encounterIndex*/ 2, /*orderOverride*/ 2),
            MakeBossWithBit(56732, 960, "Liu Flameheart", 916.0f, -2581.8f, 179.8f,
                            /*encounterIndex*/ 1, /*orderOverride*/ 3),
        };
        p.reorder = { {56448, 1}, {56439, 4} };
        t.push_back(std::move(p));
    }

    // --- Stormstout Brewery (961) ----------------------------------------
    // Ook-Ook and Hoptallus are spawned; Yan-Zhu (59479) appears in the last
    // room, where Chen Stormstout (64361) waits, after the alemental waves.
    {
        BossRosterPatch p;
        p.mapId = 961;
        p.add = {
            MakeBossWithBit(59479, 961, "Yan-Zhu the Uncasked", -668.2f, 1132.6f, 166.9f,
                            /*encounterIndex*/ 2),
        };
        t.push_back(std::move(p));
    }

    // --- Mogu'shan Palace (994) ------------------------------------------
    // DBC: Xin 1, Trial of the King 2, Gekkan 3. Path: the Trial, Gekkan, Xin.
    // The Trial has no boss of its own: Kuai, Ming and Haiyan take turns in
    // the arena. Anchor the Trial on Kuai the Brute (61442) with the Trial's
    // bit, so the party stays in the arena until the whole Trial is done.
    {
        BossRosterPatch p;
        p.mapId = 994;
        p.add = {
            MakeBossWithBit(61442, 994, "Trial of the King", -4216.0f, -2583.3f, 17.6f,
                            /*encounterIndex*/ 2, /*orderOverride*/ 1),
        };
        p.reorder = { {61243, 2}, {61398, 3} };
        t.push_back(std::move(p));
    }

    // --- Scarlet Halls (1001) --------------------------------------------
    // DBC: Koegler 0, Harlan 1, Braun 2. Path is the reverse.
    {
        BossRosterPatch p;
        p.mapId = 1001;
        p.reorder = { {59303, 1}, {58632, 2}, {59150, 3} };
        t.push_back(std::move(p));
    }

    // --- Siege of Niuzao Temple (1011) -----------------------------------
    // DBC: Pa'valak 0, Ner'onok 1, Jin'bak 2, Vo'jak 3. Path: Jin'bak,
    // Vo'jak, Pa'valak, Ner'onok. Vo'jak (61634) has no spawn row: he attacks
    // the Shado-Pan camp at the barrels (Yang Ironclaw, Li and Lo Chu).
    {
        BossRosterPatch p;
        p.mapId = 1011;
        p.add = {
            MakeBossWithBit(61634, 1011, "Commander Vo'jak", 1527.1f, 5299.9f, 184.7f,
                            /*encounterIndex*/ 3, /*orderOverride*/ 2),
        };
        p.reorder = { {61567, 1}, {61485, 3}, {62205, 4} };
        t.push_back(std::move(p));
    }
}
