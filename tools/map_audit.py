#!/usr/bin/env python3
"""Audit every map for gaps: monsters, NPCs, quests and portals (#91).

    map_audit.py --from data/original/tw-2008 --client "<client install>" [--no-servers]

--from is the server data folder, as tools/import_original_data.py takes it (it holds system/).
The audit first runs that import into <out>/server and checks its output, the data the servers
actually load (#105): terrain under the names the Map server opens, the per-map farm files, the
converted tables, the files added from data/minimal, English text. --client is a client install
(Data/, System/Map/). The maps are the ones named in MapName ([CC]Header/CommonGameDefine.h).
Each map is checked at three levels (CONTEXT.md, "Gap"):

1. Missing: is the map's data there, and how much of it (MapChannel.bin, terrain, Monster_NN.bin,
   StaticNpc.bin, QuestNpcList.bin, QuestScript.bin, MapMoveList.bin, LoginPoint.bin).
2. Inconsistent: does everything the data refers to exist and fit (MonsterList, NpcList and
   NpcChxList, the client's models and Npc_Script.bin, items, quests, maps, walkable ground in
   the terrain the server loads, the same terrain in the client once the import's output is
   copied into it).
3. Failing: a Map server for the map, run alone in Docker (image luna-server) against the local
   database, loads it: it reaches "MAP SERVER START" and its "MAP LOADED" line (written 20 s in)
   reports as many monsters (of the kinds MonsterList has) and static NPC entries as the data holds.

It also lists, for every map, what the client or the code expects there that the server data
lacks ("expected but absent"), so the maps with no data show how much could be rebuilt, and
notes that are no gap but explain one (a challenge zone's spawns, art shared with another map).

What isn't a gap (#117): the date dungeons DateMatching.bin lists as challenge zones get their
monsters from ChallengeZoneMonster<map><section>.bin and need no NPCs; the guild tournament map
(GTMAPNUM) needs no spawns, NPCs or portals; the portals DateMatching.bin lists are entered
through the date-matching dialog, so they need no marker or walkable spot, and so are the ones in
a map's corner that only record where a quest's *MAPCHANGE lands (#93); monsters summoned by
items (MonSummonItem.bin), bosses (SummonList.bin's files) and field bosses (FieldBossList.bin)
count as spawned. SiegeRecall.bin's siege objects count too, and are checked against MonsterList. A siege
dungeon (SiegeDungeon.bin) is entered from the castles' teleport lists, not a portal (#98). A town needs no
spawn file: the 2008 server set's MapServerDesc.txt marks its towns *VILLAGE 1 (#96).

Output: a detailed report under build/map-audit/ (names, positions, every broken reference; not
committed) and a summary, docs/map-audit.md, which names nothing from the 2008 data: only the
code's English map names, counts and IDs. The 2008 data stays out of the public repo.
"""
import argparse
import collections
import datetime
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mhbin  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "[CC]Header" / "CommonGameDefine.h"
GT_HEADER = ROOT / "[Server]Map" / "GuildTournamentMgr.h"
TILE = 50.0  # TILECOLLISON_DETAIL, [Server]Map/TileManager.h
TFA_COLLISON = 1  # [Server]Map/FixedTile.h
POTAL_RAD = 308  # [CC]Header/GameResourceManager.h: how near a portal the client must walk to use it
CODE_DIRS = ["[Server]Map", "[Server]Agent", "[Server]Distribute", "[Client]LUNA", "[CC]Header", "[CC]Quest",
             "[CC]RecallInfo", "[CC]SiegeDungeon", "[CC]Skill", "[CC]BattleSystem", "[CC]ServerModule", "hseos"]
# Object kinds a spawn file may add (EObjectKind, [Server]Map/Object.h).
NPC_KIND = 2
MONSTER_KINDS = set(range(32, 39))
PORTAL_ROLE = 21  # NPC_ROLE, [CC]Header/CommonGameDefine.h
LEVELS = ("missing", "inconsistent", "failing")


# ---------------------------------------------------------------- reading the data

def lines(blob: bytes):
    return blob.split(b"\n")


def tokens(line: bytes):
    return line.replace(b"\r", b"").split()


def num(token, kind=int):
    try:
        return kind(token.decode() if isinstance(token, bytes) else token)
    except (ValueError, AttributeError):
        return None


def text(token: bytes) -> str:
    """2008 data text (Big5), for the detailed report only."""
    return token.decode("big5", "replace").replace("^s", " ")


class Files:
    """Case-insensitive access to a folder tree, as the Windows and Linux servers open files."""

    def __init__(self, root: Path):
        self.root = root
        self.index = {}
        if root.is_dir():
            for path in root.rglob("*"):
                if path.is_file():
                    self.index[str(path.relative_to(root)).replace("\\", "/").lower()] = path

    def find(self, rel: str):
        return self.index.get(rel.replace("\\", "/").lstrip("./").lower())

    def read(self, rel: str):
        path = self.find(rel)
        if path is None:
            return None
        blob = path.read_bytes()
        if path.suffix.lower() in (".bin", ".bmhm", ".befl"):
            try:
                return mhbin.decode(blob)
            except ValueError:
                return blob
        return blob


def pak_names(path: Path):
    """File names in a 4DyuchiFileStorage pack (4DyuchiFileStorage/typedef.h)."""
    blob = path.read_bytes()
    _, count = struct.unpack_from("<II", blob)
    offset, names = 92, []
    for _ in range(count):
        _, real, name_len = struct.unpack_from("<III", blob, offset)
        names.append(blob[offset + 32:offset + 32 + name_len].decode("cp949", "replace").lower())
        offset += 32 + name_len + 1 + real
    return names


class Terrain:
    """A .ttb file: width, height (int32), then one WORD attribute per 50x50 tile."""

    def __init__(self, blob: bytes, name: str):
        self.name = name
        self.width, self.height = struct.unpack_from("<ii", blob)
        self.blob = blob

    def walkable(self, x: float, z: float) -> bool:
        tx, tz = int(x / TILE), int(z / TILE)
        if x < 0 or z < 0 or tx >= self.width or tz >= self.height:
            return False
        offset = 8 + 2 * (tz * self.width + tx)
        if offset + 1 >= len(self.blob):
            return False
        return self.blob[offset] != TFA_COLLISON


def map_names():
    """MapName from [CC]Header/CommonGameDefine.h: number -> English code name."""
    source = HEADER.read_bytes().decode("cp949", "replace")
    body = source[source.index("enum MapName"):]
    body = body[body.index("{") + 1:body.index("};")]
    names, value = {}, -1
    for raw in body.splitlines():
        line = raw.split("//")[0].strip().rstrip(",").strip()
        if not line:
            continue
        name, _, expr = line.partition("=")
        name = name.strip()
        value = int(expr.strip()) if expr.strip() else value + 1
        if name not in ("MapNameNone", "MAX_MAP_NUM"):
            names[value] = name
    return names


class Data:
    """The server data and the client install, parsed."""

    def __init__(self, server_root: Path, client_root: Path):
        """server_root: the output of tools/import_original_data.py (it holds System/)."""
        system = next((p for p in server_root.iterdir() if p.is_dir() and p.name.lower() == "system"), server_root / "System")
        self.server = Files(system)
        self.client = Files(client_root)
        self.warnings = []
        self.load_tables()
        self.load_client()

    def table(self, name):
        blob = self.server.read(f"Resource/{name}")
        if blob is None:
            self.warnings.append(f"server data has no Resource/{name}")
            return []
        return [tokens(line) for line in lines(blob) if tokens(line) and not tokens(line)[0].startswith(b"//")]

    def load_tables(self):
        self.channels = {}
        blob = self.server.read("MapChannel.bin") or b""
        for t in map(tokens, lines(blob)):
            if len(t) >= 3 and t[0] == b"$MAP_CHANNEL":
                self.channels[num(t[1])] = num(t[2])

        # MonsterList as the import writes it (125 fields): kind, name, English name, model, four
        # more, object kind, target type, ... The import adds its two columns at 1 and 9, which
        # leaves the model at 3 and the object kind at 8. StaticNpc gains a last column (8 fields).
        self.monsters = {}
        for t in self.table("MonsterList.bin"):
            if len(t) > 8 and num(t[0]) is not None:
                self.monsters[num(t[0])] = {"name": text(t[2]), "model": t[3].decode("latin1").lower(),
                                            "object_kind": num(t[8])}
        # NpcList: kind, name, model number, job, scale, height, show job.
        # The client finds a kind's row by position, as m_NpcList[kind - 1]
        # (CGameResourceManager::GetNpcInfo), so row i must hold kind i + 1 (npc_rows keeps the order).
        self.npc_kinds, self.npc_rows = {}, []
        for t in self.table("NpcList.bin"):
            if len(t) >= 3 and num(t[0]) is not None:
                self.npc_kinds[num(t[0])] = {"name": text(t[1]), "model": num(t[2]),
                                             "job": num(t[3]) if len(t) > 3 else None}
                self.npc_rows.append(num(t[0]))
        rows = self.table("NpcChxList.bin")
        self.npc_models = [r[0].decode("latin1").lower() for r in rows[1:]] if rows else []
        # StaticNpc and QuestNpcList: map, NPC kind, name, unique index, x, z, direction.
        self.npcs = []
        for source in ("StaticNpc.bin", "QuestNpcList.bin"):
            for t in self.table(source):
                if len(t) >= 6 and num(t[0]) is not None:
                    self.npcs.append({"source": source, "map": num(t[0]), "kind": num(t[1]), "name": text(t[2]),
                                      "id": num(t[3]), "x": num(t[4], float), "z": num(t[5], float)})
        self.npc_ids = {n["id"] for n in self.npcs}
        self.items = {num(t[0]) for t in self.table("ItemList.bin") if num(t[0]) is not None}
        self.quest_items = {num(t[0]) for t in self.table("QuestItemList.bin") if num(t[0]) is not None}

        # LoginPoint: index, name, map, point count, x z per point, model.
        self.logins = []
        for t in self.table("LoginPoint.bin"):
            if len(t) >= 4 and num(t[0]) is not None:
                count = num(t[3]) or 0
                points = [(num(t[4 + 2 * i], float), num(t[5 + 2 * i], float)) for i in range(count) if len(t) > 5 + 2 * i]
                self.logins.append({"id": num(t[0]), "name": text(t[1]), "map": num(t[2]), "points": points})
        # MapMoveList (read by the Agent and the client) and MapChange (read by nothing in this
        # source): index, map name, portal name, map, destination, x z, destination x z, model.
        self.portals = self.portal_table("MapMoveList.bin")
        self.old_portals = self.portal_table("MapChange.bin")
        self.scroll_maps = [num(t[0]) for t in self.table("MapMoveScroll.bin") if num(t[0]) is not None]
        self.siege_scrolls = []
        for source in ("MapMoveScroll_81.bin", "MapMoveScroll_83.bin"):
            for t in self.table(source):
                if len(t) >= 3:
                    self.siege_scrolls.append({"source": source, "map": num(t[0]), "x": num(t[1], float), "z": num(t[2], float)})
        # SiegeDungeon.bin: the siege dungeons, one map number a line up to END (CSiegeDungeonMgr::LoadInfo).
        self.siege_dungeons = set()
        for t in self.table("SiegeDungeon.bin"):
            if t[0] == b"END":
                break
            if num(t[0]) is not None:
                self.siege_dungeons.add(num(t[0]))

        self.load_spawns()
        self.load_summons()
        self.load_quests()
        self.load_recalls()
        self.load_date_matching()
        self.load_quest_warps()

    def portal_table(self, name):
        out = []
        for t in self.table(name):
            if len(t) >= 9 and num(t[0]) is not None:
                out.append({"source": name, "id": num(t[0]), "from_name": text(t[1]), "name": text(t[2]),
                            "map": num(t[3]), "to": num(t[4]), "x": num(t[5], float), "z": num(t[6], float),
                            "to_x": num(t[7], float), "to_z": num(t[8], float)})
        return out

    def load_spawns(self):
        """Monster_NN.bin, parsed as CAISystem::Load does ([Server]Map/AISystem.cpp)."""
        self.spawns = {}
        for rel, path in self.server.index.items():
            m = re.fullmatch(r"resource/monster_(\d+)\.bin", rel)
            if not m:
                continue
            groups, adds = set(), []
            group = "group 0"
            for line in lines(self.server.read(rel)):
                parts = re.split(rb"[ \t{}$#\r]+", line)
                parts = [p for p in parts if p]
                if not parts or parts[0].startswith(b"@"):
                    continue
                key = parts[0].lower()
                if key in (b"group", b"unique"):
                    group = f"{key.decode()} {num(parts[1]) if len(parts) > 1 else 0}"
                    groups.add(group)
                elif key in (b"add", b"uniqueadd") and len(parts) >= 6:
                    adds.append({"group": group, "object_kind": num(parts[1]), "kind": num(parts[3]),
                                 "x": num(parts[4], float), "z": num(parts[5], float), "unique": key == b"uniqueadd"})
            self.spawns[int(m.group(1))] = {"file": path.name, "groups": groups, "adds": adds}
        # Date dungeons: ChallengeZoneMonster<map><section>.bin, kind count x z delay (SHDateManager).
        self.challenge = collections.defaultdict(list)
        for rel, path in self.server.index.items():
            m = re.fullmatch(r"resource/challengezonemonster(\d+)(\d\d)\.bin", rel)
            if not m:
                continue
            for t in map(tokens, lines(self.server.read(rel))):
                if len(t) >= 4 and num(t[0]) is not None:
                    self.challenge[int(m.group(1))].append({"file": path.name, "kind": num(t[0]), "count": num(t[1]),
                                                            "x": num(t[2], float), "z": num(t[3], float)})

    def listed_file(self, name):
        """A file a list file names, as "system/resource/Summon1" (read with ".bin" added)."""
        name = name.decode("latin1").replace("\\", "/")
        name = re.sub(r"^\.?/?system/", "", name, flags=re.I)
        return self.server.read(name + ".bin")

    def load_summons(self):
        """Monsters created by something other than a spawn file (#117).

        - MonSummonItem.bin: #BOSS and #NORMAL kinds an item summons (CItemManager::LoadMonSummonItemInfo).
        - BossMonsterfileList.bin -> Boss_*.bin: a boss ($MONSTERKIND) and the SummonList.bin file
          its states summon groups from (*SUMMONFILENUM); SummonList.bin -> Summon<N>.bin: #ADD
          lines (object kind, id, monster kind, x, z) ([Server]Map/BossMonsterManager.cpp).
        - FieldBossList.bin: boss kind, object kind, minion kind, minion count, ...
          ([Server]Map/FieldBossMonsterManager.cpp).
        - SiegeRecall.bin: #ADD_OBJECT and #DIE_RECALL_OBJ (map, monster kind, x, z, ...), the siege
          objects the Agent tells a Map server to create ([Server]Agent/SiegeRecallMgr.cpp).
        """
        self.item_summons = set()
        for t in self.table("MonSummonItem.bin"):
            if t[0] in (b"#BOSS", b"#NORMAL") and len(t) > 1 and num(t[1]) is not None:
                self.item_summons.add(num(t[1]))
        self.summon_files = {}  # SummonList number -> monster kinds
        for t in self.table("SummonList.bin"):
            if len(t) >= 2 and num(t[0]) is not None:
                blob = self.listed_file(t[1]) or b""
                self.summon_files[num(t[0])] = {num(x[3]) for x in map(tokens, lines(blob))
                                                 if len(x) >= 4 and x[0] == b"#ADD" and num(x[3]) is not None}
        self.bosses = {}  # boss kind -> SummonList numbers it summons from
        for t in self.table("BossMonsterfileList.bin"):
            if len(t) >= 2:
                kind, calls = None, set()
                for x in map(tokens, lines(self.listed_file(t[1]) or b"")):
                    if len(x) >= 2 and x[0] == b"$MONSTERKIND":
                        kind = num(x[1])
                    elif len(x) >= 2 and x[0] == b"*SUMMONFILENUM" and num(x[1]) is not None:
                        calls.add(num(x[1]))
                if kind is not None:
                    self.bosses[kind] = calls
        self.field_bosses = {num(t[0]): num(t[2]) for t in self.table("FieldBossList.bin")
                             if len(t) >= 3 and num(t[0]) is not None and num(t[2])}
        self.siege_objects = []
        for t in self.table("SiegeRecall.bin"):
            if t[0] in (b"#ADD_OBJECT", b"#DIE_RECALL_OBJ") and len(t) >= 5:
                self.siege_objects.append({"map": num(t[1]), "kind": num(t[2]), "x": num(t[3], float), "z": num(t[4], float)})

    def load_date_matching(self):
        """DateMatching.bin (CSHDateManager::LoadDateInfo, hseos/Date/SHDateManager.cpp): sections
        end with END_KIND; section 1 lists the MapMoveList indices of the date zones, section 2 the
        challenge zones as map and MapMoveList index. Players reach both through the date-matching
        dialog, not by walking to a portal."""
        self.date_warps, self.challenge_maps = set(), set()
        section = 0
        for raw in lines(self.server.read("Resource/DateMatching.bin") or b""):
            if b"//" in raw or not tokens(raw):
                continue
            if b"END_KIND" in raw:
                section += 1
                continue
            t = [num(x) for x in tokens(raw)]
            if section == 1 and t[0] is not None:
                self.date_warps.add(t[0])
            elif section == 2 and len(t) >= 2 and None not in t[:2]:
                self.challenge_maps.add(t[0])
                self.date_warps.add(t[1])

    def load_quest_warps(self):
        """MapMoveList portals that only record where a quest's *MAPCHANGE lands (#93): the source
        is in the map's corner, where the client's walk-in check (CheckMapChange, within POTAL_RAD)
        never fires, and the destination is a quest's map change point. Like the date-matching
        warps, the Agent still finds them by destination (CServerSystem::GetMapChangeIndex), so
        they stay; they need no marker or walkable spot."""
        self.quest_warps = {}
        arrivals = {}
        for q in self.quests.values():
            for ref in q["refs"]:
                if ref[1] == "map" and ref[3] is not None and ref[4] is not None:
                    arrivals.setdefault((ref[2], ref[3], ref[4]), set()).add(q["id"])
        for p in self.portals:
            quests = arrivals.get((p["to"], p["to_x"], p["to_z"]))
            if quests and p["x"] < POTAL_RAD and p["z"] < POTAL_RAD:
                self.quest_warps[p["id"]] = sorted(quests)

    def load_quests(self):
        """QuestScript.bin ([CC]Quest/QuestScriptLoader.cpp). The server reads only the quest number
        after $QUEST; the two numbers after it are the map and the NPC the quest starts at."""
        self.quests = {}
        quest = None
        sub = None
        for raw in lines(self.server.read("Resource/QuestScript.bin") or b""):
            t = tokens(raw)
            if not t:
                continue
            if t[0] == b"$QUEST" and len(t) >= 2:
                quest = {"id": num(t[1]), "map": num(t[2]) if len(t) > 2 else None,
                         "npc": num(t[3]) if len(t) > 3 else None, "subs": set(), "refs": []}
                self.quests[quest["id"]] = quest
                continue
            if quest is None:
                continue
            if t[0] == b"$SUBQUEST" and len(t) >= 2:
                sub = num(t[1])
                quest["subs"].add(sub)
            for i, token in enumerate(t):
                args = [num(a) for a in t[i + 1:i + 4]]
                ref = None
                if token in (b"@TALKTONPC", b"@NPC"):
                    ref = ("npc", args[0])
                elif token == b"@HUNT":
                    ref = ("monster", args[0])
                elif token in (b"*TAKEITEM", b"*GIVEITEM"):
                    ref = ("item", args[0])
                elif token in (b"*TAKEQUESTITEM", b"*GIVEQUESTITEM", b"*TAKEQUESTITEMFQW", b"*TAKEQUESTITEMFW"):
                    ref = ("quest item", args[0])
                elif token == b"*MAPCHANGE":
                    ref = ("map", args[0], num(t[i + 2], float) if len(t) > i + 2 else None,
                           num(t[i + 3], float) if len(t) > i + 3 else None)
                elif token in (b"&QUEST", b"&RUNNING_QUEST"):
                    ref = ("quest", args[0])
                elif token in (b"*STARTSUB", b"*ENDOTHERSUB"):
                    ref = ("subquest", args[0], args[1] if len(args) > 1 else None)
                if ref and ref[1] is not None:
                    quest["refs"].append((sub,) + ref)
        self.hunted = {r[2] for q in self.quests.values() for r in q["refs"] if r[1] == "monster"}

        self.quest_regen = []
        current = None
        for t in map(tokens, lines(self.server.read("Resource/QuestRegen.bin") or b"")):
            if t and t[0].upper() == b"$REGENTYPE" and len(t) > 1:
                current = num(t[1])
            elif t and t[0] == b"#MONSTER" and len(t) > 2:
                self.quest_regen.append({"regen": current, "kind": num(t[2])})

    def load_recalls(self):
        """NpcRecallInfo.bin ([Server]Map/NpcRecallMgr.cpp)."""
        self.recalls = []
        current = None
        for t in map(tokens, lines(self.server.read("Resource/NpcRecallInfo.bin") or b"")):
            if not t:
                continue
            if t[0].startswith(b"$"):
                current = {"type": t[0].decode()[1:]}
                self.recalls.append(current)
            elif current is not None and t[0].startswith(b"#") and len(t) > 1:
                current[t[0].decode()[1:].lower()] = num(t[1], float)

    def load_client(self):
        self.paks = {}
        pak_dir = self.client.root / "Data" / "3Ddata"
        for path in sorted(pak_dir.glob("*.pak")) if pak_dir.is_dir() else []:
            self.paks[path.stem.lower()] = set(pak_names(path))
        self.client_files = set().union(*self.paks.values()) if self.paks else set()
        if not self.paks:
            self.warnings.append(f"no Data/3Ddata/*.pak in {self.client.root}")
        # Only the NPC numbers are read. A check that reads a hyperlink's link type must add 1 to
        # it, as CNpcScriptManager does: the file's link types are one less than LINKTYPE
        # ([Client]LUNA/cPage.h, NpcScriptManager.cpp).
        self.dialog_npcs = set()
        blob = self.client.read("Data/Script/NPC/Npc_Script.bin")
        if blob is None:
            self.warnings.append("client has no Data/Script/NPC/Npc_Script.bin")
        for t in map(tokens, lines(blob or b"")):
            if len(t) >= 2 and t[0] == b"#NPCID":
                self.dialog_npcs.add(num(t[1]))
        self.mapsets = {}
        for rel in self.client.index:
            m = re.fullmatch(r"data/script/mapset/map(\d+)\.bmhm", rel)
            if m:
                setting = {}
                for t in map(tokens, lines(self.client.read(rel))):
                    if len(t) >= 2 and t[0].startswith(b"*"):
                        setting[t[0].decode().lstrip("*").upper()] = t[1].decode("latin1")
                self.mapsets[int(m.group(1))] = setting

    def terrain(self, files: Files, rel: str):
        blob = files.read(rel)
        return Terrain(blob, rel) if blob and len(blob) >= 8 else None


# ---------------------------------------------------------------- code references

def scan_code(names):
    """Map numbers and kinds written into the code: map name constants, map number comparisons,
    the per-map files it opens, the dungeon processors' monster kinds."""
    refs = collections.defaultdict(list)
    by_name = {v: k for k, v in names.items()}
    name_re = re.compile(r"\b(" + "|".join(sorted(by_name, key=len, reverse=True)) + r")\b")
    num_re = re.compile(r"(?:GetMapNum\s*\(\s*\)|MapNum|wMapNum|mapType|MapType)\s*[!=]=\s*(\d+)\b")
    for folder in CODE_DIRS:
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix.lower() not in (".cpp", ".h") or not path.is_file():
                continue
            rel = str(path.relative_to(ROOT))
            for i, line in enumerate(path.read_bytes().decode("cp949", "replace").splitlines(), 1):
                code = line.split("//")[0]
                if path == HEADER and "enum MapName" in code:
                    continue
                for m in name_re.finditer(code):
                    if path != HEADER:
                        refs[by_name[m.group(1)]].append(f"{rel}:{i}")
                for m in num_re.finditer(code):
                    refs[int(m.group(1))].append(f"{rel}:{i}")
    dungeon = {}
    mgr = (ROOT / "[Server]Map" / "Dungeon" / "DungeonMgr.cpp").read_bytes().decode("cp949", "replace")
    for m in re.finditer(r"\{\s*(\w+)\s*,\s*CDungeonProcessor(\w+)::Clone\s*\}", mgr):
        if m.group(1) in by_name:
            src = ROOT / "[Server]Map" / "Dungeon" / f"DungeonProcessor{m.group(2)}.cpp"
            if not src.is_file():
                continue
            kinds = sorted({int(k) for k in re.findall(r"MonsterKind\s*=\s*(\d+)", src.read_bytes().decode("cp949", "replace"))})
            dungeon[by_name[m.group(1)]] = (src.name, [k for k in kinds if k])
    return refs, dungeon


def village_maps(src: Path):
    """The maps the server set's MapServerDesc.txt (<src>/config/Serverset/<n>/) marks *VILLAGE 1:
    towns, where players are in peace mode (CMHMap::IsVillage). The import doesn't write this file;
    the servers read config/local's (docs/running-locally.md)."""
    villages = set()
    config = next((p for p in src.iterdir() if p.is_dir() and p.name.lower() == "config"), None) if src.is_dir() else None
    for path in sorted(config.rglob("*")) if config else []:
        if path.name.lower() != "mapserverdesc.txt":
            continue
        for m in re.finditer(r"\$MAPNUM\s+(\d+)\s*\{([^}]*)\}", path.read_text("latin1")):
            if re.search(r"\*VILLAGE\s+1\b", m.group(2)):
                villages.add(int(m.group(1)))
    return villages


def gt_map():
    """The guild tournament's map: GTMAPNUM in [Server]Map/GuildTournamentMgr.h."""
    m = re.search(r"#define\s+GTMAPNUM\s+(\d+)", GT_HEADER.read_text("cp949", "replace")) if GT_HEADER.is_file() else None
    return int(m.group(1)) if m else None


# Optional files the Map server opens for its own map (besides Monster_NN.bin). Of the farm files
# it reads only FarmRenderObjP<NN>.bin; FarmRenderObj<NN>.bin is read by the client alone
# (CSHFarmManager::LoadFarmInfo, hseos/Farm/SHFarmManager.cpp, under #if !defined(_MAPSERVER_)).
PER_MAP_FILES = ["Resource/trigger_{:02d}.bin", "Resource/fishing_{:02d}.bin", "Resource/FarmRenderObjP{:02d}.bin"]


# ---------------------------------------------------------------- the audit

class MapReport:
    def __init__(self, number, name):
        self.number, self.name = number, name
        self.counts = collections.Counter()
        self.gaps = {level: [] for level in LEVELS}
        self.absent = []
        self.notes = []
        self.details = []
        self.level3 = None  # None: not run

    def gap(self, level, summary, detail=None):
        if summary not in self.gaps[level]:
            self.gaps[level].append(summary)
        if detail:
            self.details.append(f"[{level}] {detail}")


def walkable_share(blob):
    """The share of a .ttb file's tiles that aren't blocked, or None."""
    if not blob or len(blob) < 8:
        return None
    width, height = struct.unpack_from("<ii", blob)
    tiles = blob[8:8 + 2 * width * height:2]
    return sum(1 for t in tiles if t != TFA_COLLISON) / len(tiles) if tiles else None


def plural(n, word):
    return f"{n} {word}" + ("" if n == 1 else "s")


def id_list(values, limit=12):
    values = sorted(set(values))
    shown = ", ".join(str(v) for v in values[:limit])
    return shown + (f" and {len(values) - limit} more" if len(values) > limit else "")


class Audit:
    def __init__(self, data: Data, names, villages=()):
        self.d = data
        self.names = names
        self.villages = set(villages)
        self.reports = {n: MapReport(n, names[n]) for n in sorted(names)}
        self.global_gaps = []
        self.global_details = []
        self.code_refs, self.dungeons = scan_code(names)
        self.gt_map = gt_map()

    def has_data(self, number):
        return number in self.d.channels

    def destination_problem(self, number):
        if number not in self.names:
            return f"map {number} (not in MapName)"
        if not self.has_data(number):
            return f"map {number} (no server data)"
        return None

    def server_terrain(self, number):
        """The terrain the Map server loads: system/map/<n>.ttb, as sprintf("%d") names it."""
        return self.d.terrain(self.d.server, f"map/{number}.ttb")

    def client_terrain(self, number):
        """The terrain the client loads: System/Map/<the Mapset's *TILE>. Copying the import's
        output into the client install replaces the files the data has, so take those from the data.
        Returns (file name, blob, the client install's own copy)."""
        tile = (self.d.mapsets.get(number) or {}).get("TILE", f"{number}.ttb").replace("../map/", "")
        own = self.d.client.read(f"System/Map/{tile}")
        data = self.d.server.read(f"map/{tile}")
        return tile, data if data else own, own

    def run(self):
        for number, r in self.reports.items():
            self.level1(number, r)
            self.level2(number, r)
            self.absent_checks(number, r)
        self.global_checks()

    # ---- level 1: missing
    def level1(self, n, r):
        d = self.d
        r.counts["channels"] = d.channels.get(n, 0)
        if n not in d.channels:
            r.gap("missing", "no MapChannel.bin entry (no server data)")
        if self.server_terrain(n) is None:
            r.gap("missing", "no server terrain (system/map/%d.ttb)" % n)
        spawn = d.spawns.get(n)
        if spawn:
            r.counts["groups"] = len(spawn["groups"])
            r.counts["monsters"] = sum(1 for a in spawn["adds"] if a["object_kind"] in MONSTER_KINDS)
            # The ones the Map server can create: a kind not in MonsterList is an inconsistency
            # (level 2), and the server skips it.
            r.counts["creatable monsters"] = sum(1 for a in spawn["adds"]
                                                 if a["object_kind"] in MONSTER_KINDS and a["kind"] in d.monsters)
            r.counts["spawn NPCs"] = sum(1 for a in spawn["adds"] if a["object_kind"] == NPC_KIND)
        # A challenge zone's monsters come from its ChallengeZoneMonster files, and the guild
        # tournament map holds only the guilds' players: neither needs a spawn file or NPCs.
        challenge = n in d.challenge_maps and d.challenge.get(n)
        tournament = n == self.gt_map
        if challenge:
            files = sorted({c["file"] for c in d.challenge[n]})
            r.notes.append(f"challenge zone (DateMatching.bin): its monsters come from {files[0]}"
                           + (f" and {len(files) - 1} more section files" if len(files) > 1 else "")
                           + ", not a spawn file; it needs no NPCs")
        if tournament:
            r.notes.append("guild tournament map (GTMAPNUM): it needs no spawn file, NPCs or portals")
        # A town may have no monsters at all: map 52, the siege's village, ran that way in 2008 (#96).
        village = n in self.villages
        if village and not spawn:
            r.notes.append("town: the 2008 server set's MapServerDesc.txt marks it a village (*VILLAGE 1), "
                           "so it needs no spawn file")
        if not spawn and not challenge and not tournament and not village:
            r.gap("missing", f"no spawn file (Monster_{n:02d}.bin)")
        if d.challenge.get(n):
            r.counts["challenge monsters"] = len(d.challenge[n])
        npcs = [x for x in d.npcs if x["map"] == n]
        r.counts["NPCs"] = sum(1 for x in npcs if x["source"] == "StaticNpc.bin")
        r.counts["quest NPCs"] = sum(1 for x in npcs if x["source"] == "QuestNpcList.bin")
        if not npcs and not challenge and not tournament:
            r.gap("missing", "no NPC placements (StaticNpc.bin, QuestNpcList.bin)")
        r.counts["quests"] = sum(1 for q in d.quests.values() if q["map"] == n)
        r.counts["portals out"] = sum(1 for p in d.portals if p["map"] == n)
        r.counts["portals in"] = sum(1 for p in d.portals if p["to"] == n)
        # A siege dungeon is entered from a castle's teleport list (MapMoveScroll_81/83.bin), which
        # only the castle's guild can use (CSiegeWarfareMgr, MP_SIEGEWARFARE_CHANGEMAP_GUILDCOMMITTEE),
        # not through a portal (#98, #113).
        scrolls = sorted({s["source"] for s in d.siege_scrolls if s["map"] == n})
        siege_dungeon = n in d.siege_dungeons and scrolls
        if siege_dungeon:
            r.notes.append(f"siege dungeon (SiegeDungeon.bin): a castle's owning guild enters it from the castle's teleport "
                           f"list ({', '.join(scrolls)}), not through a portal")
        if not r.counts["portals out"] and not r.counts["portals in"] and not tournament and not siege_dungeon:
            r.gap("missing", "no portals (MapMoveList.bin)")
        r.counts["login points"] = sum(len(lp["points"]) for lp in d.logins if lp["map"] == n)

    # ---- level 2: inconsistent
    def level2(self, n, r):
        d = self.d
        terrain = self.server_terrain(n)

        def check_ground(what, x, z, label):
            if terrain is None or x is None or z is None:
                return True
            if not terrain.walkable(x, z):
                r.details.append(f"[inconsistent] {what} at ({x:.0f}, {z:.0f}) is on blocked ground: {label}")
                return False
            return True

        spawn = d.spawns.get(n)
        if spawn:
            bad_kind, no_model, blocked, bad_obj, bad_npc = set(), set(), 0, set(), set()
            for a in spawn["adds"]:
                if a["object_kind"] in MONSTER_KINDS:
                    m = d.monsters.get(a["kind"])
                    if m is None:
                        bad_kind.add(a["kind"])
                        r.details.append(f"[inconsistent] {spawn['file']} {a['group']}: monster kind {a['kind']} not in MonsterList")
                    elif d.client_files and m["model"] not in d.client_files:
                        no_model.add(a["kind"])
                        r.details.append(f"[inconsistent] monster kind {a['kind']} ({m['name']}): model {m['model']} not in the client's packs")
                    if not check_ground("spawn point", a["x"], a["z"], f"monster kind {a['kind']}, {a['group']}"):
                        blocked += 1
                elif a["object_kind"] == NPC_KIND:
                    if a["kind"] not in d.npc_ids:
                        bad_npc.add(a["kind"])
                else:
                    bad_obj.add(a["object_kind"])
            if bad_kind:
                r.gap("inconsistent", f"monster kinds not in MonsterList: {id_list(bad_kind)}")
            if no_model:
                r.gap("inconsistent", f"monster kinds whose model the client lacks: {id_list(no_model)}")
            if bad_npc:
                r.gap("inconsistent", f"spawn file adds NPCs with no StaticNpc entry: {id_list(bad_npc)}")
            if bad_obj:
                r.gap("inconsistent", f"spawn file uses unknown object kinds: {id_list(bad_obj)}")
            if blocked:
                r.gap("inconsistent", f"{blocked} of {len(spawn['adds'])} spawn points on blocked ground")
        siege = [o for o in d.siege_objects if o["map"] == n]
        bad = {o["kind"] for o in siege if o["kind"] not in d.monsters}
        if bad:
            r.gap("inconsistent", f"SiegeRecall.bin objects: monster kinds not in MonsterList: {id_list(bad)}")
        for o in siege:
            check_ground("siege object", o["x"], o["z"], f"SiegeRecall.bin monster kind {o['kind']}")
        for c in d.challenge.get(n, []):
            if c["kind"] not in d.monsters:
                r.gap("inconsistent", f"challenge zone monster kind {c['kind']} not in MonsterList")
            check_ground("challenge zone spawn", c["x"], c["z"], f"{c['file']} kind {c['kind']}")

        npcs = [x for x in d.npcs if x["map"] == n]
        # Portals and login points are drawn by StaticNpc rows with the portal's or login point's
        # index as their unique index; those have no dialog.
        markers = {p["id"] for p in d.portals} | {lp["id"] for lp in d.logins}
        bad_kind, no_model, no_dialog, blocked = set(), set(), set(), 0
        for x in npcs:
            label = f"{x['source']} NPC {x['id']} ({x['name']}), kind {x['kind']}"
            kind = d.npc_kinds.get(x["kind"])
            if kind is None:
                bad_kind.add(x["kind"])
                r.details.append(f"[inconsistent] {label}: kind not in NpcList")
            else:
                model = d.npc_models[kind["model"]] if kind["model"] is not None and 0 <= kind["model"] < len(d.npc_models) else None
                if model is None:
                    no_model.add(x["kind"])
                    r.details.append(f"[inconsistent] {label}: model number {kind['model']} not in NpcChxList")
                elif d.client_files and model not in d.client_files:
                    no_model.add(x["kind"])
                    r.details.append(f"[inconsistent] {label}: model {model} not in the client's packs")
            if x["source"] == "StaticNpc.bin" and d.dialog_npcs and x["id"] not in d.dialog_npcs and x["id"] not in markers:
                no_dialog.add(x["id"])
                r.details.append(f"[inconsistent] {label}: no dialog in Npc_Script.bin")
            if not check_ground("NPC", x["x"], x["z"], label):
                blocked += 1
        if bad_kind:
            r.gap("inconsistent", f"NPC kinds not in NpcList: {id_list(bad_kind)}")
        if no_model:
            r.gap("inconsistent", f"NPC kinds whose model the client lacks: {id_list(no_model)}")
        if no_dialog:
            r.gap("inconsistent", f"NPCs with no dialog in Npc_Script.bin: {id_list(no_dialog)}")
        if blocked:
            r.gap("inconsistent", f"{blocked} of {len(npcs)} NPCs on blocked ground")

        # Quests that start on this map.
        for q in (q for q in d.quests.values() if q["map"] == n):
            refs = [(None, "npc", q["npc"])] + q["refs"] if q["npc"] else q["refs"]
            for ref in refs:
                kind, value = ref[1], ref[2]
                problem = None
                if kind == "npc" and value not in d.npc_ids:
                    problem = f"NPC {value} is placed on no map"
                elif kind == "monster" and value and value not in d.monsters:
                    problem = f"monster kind {value} not in MonsterList"
                elif kind == "monster" and value and not self.spawned_anywhere(value):
                    problem = f"monster kind {value} is spawned on no map"
                elif kind == "item" and value not in d.items:
                    problem = f"item {value} not in ItemList"
                elif kind == "quest item" and value not in d.quest_items:
                    problem = f"quest item {value} not in QuestItemList"
                elif kind == "quest" and value not in d.quests:
                    problem = f"refers to quest {value}, which doesn't exist"
                elif kind == "subquest" and (value not in d.quests or (ref[3] is not None and ref[3] not in d.quests[value]["subs"])):
                    problem = f"starts subquest {value}/{ref[3]}, which doesn't exist"
                elif kind == "map":
                    problem = self.destination_problem(value)
                    if problem is None:
                        dest = self.server_terrain(value)
                        if dest and ref[3] is not None and not dest.walkable(ref[3], ref[4] or 0):
                            problem = f"moves players to blocked ground on map {value}"
                if problem:
                    r.gap("inconsistent", f"quest {q['id']}: {problem}", f"quest {q['id']} subquest {ref[0]}: {problem}")

        # Portals from this map, in MapMoveList.bin (used) and MapChange.bin (read by nothing).
        # The ones DateMatching.bin lists are entered through the date-matching dialog: they have
        # no marker or spot to walk to, so only their destination counts.
        warps = sorted(p["id"] for p in d.portals if p["map"] == n and p["id"] in d.date_warps)
        if warps:
            r.notes.append((f"portals {id_list(warps)}: date-matching warps" if len(warps) > 1 else
                            f"portal {warps[0]}: a date-matching warp")
                           + " (DateMatching.bin), entered through the date-matching dialog")
        for p in (p for p in d.portals if p["map"] == n and p["id"] in d.quest_warps):
            r.notes.append(f"portal {p['id']}: where the map change in quest{'s' if len(d.quest_warps[p['id']]) > 1 else ''} {id_list(d.quest_warps[p['id']])} "
                           f"(QuestScript.bin) lands on map {p['to']}; it has no walk-in spot")
        for p in (p for p in d.portals + d.old_portals if p["map"] == n):
            used = p["source"] == "MapMoveList.bin" and p["id"] not in d.date_warps and p["id"] not in d.quest_warps
            tag = "" if used else " (MapChange.bin, unused)"
            label = f"{p['source']} portal {p['id']} ({p['name']}) to map {p['to']}"
            problem = self.destination_problem(p["to"])
            if problem:
                r.gap("inconsistent", f"portal {p['id']}{tag} leads to {problem}", f"{label}: {problem}")
                continue
            if used and not any(x["id"] == p["id"] for x in npcs):
                r.gap("inconsistent", f"portal {p['id']} has no StaticNpc marker, so the client shows nothing there")
            if used and not check_ground("portal", p["x"], p["z"], label):
                r.gap("inconsistent", f"portal {p['id']} stands on blocked ground")
            dest = self.server_terrain(p["to"])
            if p["source"] == "MapMoveList.bin" and dest and not dest.walkable(p["to_x"], p["to_z"]):
                r.gap("inconsistent", f"portal {p['id']} arrives on blocked ground on map {p['to']}",
                      f"{label}: arrival ({p['to_x']:.0f}, {p['to_z']:.0f}) is blocked")
        for lp in (lp for lp in d.logins if lp["map"] == n):
            for x, z in lp["points"]:
                if not check_ground("login point", x, z, f"login point {lp['id']} ({lp['name']})"):
                    r.gap("inconsistent", f"login point {lp['id']} on blocked ground")
        for s in (s for s in d.siege_scrolls if s["map"] == n):
            if not check_ground("siege scroll arrival", s["x"], s["z"], s["source"]):
                r.gap("inconsistent", f"{s['source']} arrival on blocked ground")
        for rc in (rc for rc in d.recalls if rc.get("recallmap") == n):
            # The client moves players only through a moveable NPC whose kind has PORTAL_ROLE
            # (MBI_RECALLPORTAL_CHANGEMAP, [Client]LUNA/GlobalEventFunc.cpp).
            moveable = rc["type"] == "MOVEABLE_NPC"
            kind = d.npc_kinds.get(int(rc.get("npckind", -1)))
            if kind is None:
                r.gap("inconsistent", f"NpcRecallInfo NPC {int(rc.get('npcid', 0))}: kind {int(rc.get('npckind', 0))} not in NpcList"
                      + (f" (a moveable NPC needs a kind with role {PORTAL_ROLE}, PORTAL_ROLE)" if moveable else ""))
            elif moveable and kind["job"] != PORTAL_ROLE:
                r.gap("inconsistent", f"NpcRecallInfo NPC {int(rc.get('npcid', 0))}: kind {int(rc.get('npckind', 0))} has role "
                      f"{kind['job']}, not {PORTAL_ROLE} (PORTAL_ROLE), so the client won't move players")
            if not check_ground("recalled NPC", rc.get("xpos"), rc.get("zpos"), f"NpcRecallInfo NPC {int(rc.get('npcid', 0))}"):
                r.gap("inconsistent", f"NpcRecallInfo NPC {int(rc.get('npcid', 0))} on blocked ground")
            if "changemapnum" in rc:
                problem = self.destination_problem(int(rc["changemapnum"]))
                if problem:
                    r.gap("inconsistent", f"NpcRecallInfo NPC {int(rc.get('npcid', 0))} moves players to {problem}")

        # Terrain: the server and the client should load the same file, once the import's output
        # is copied into the client (#94).
        tile, client_ttb, own = self.client_terrain(n)
        if client_ttb and terrain and client_ttb != terrain.blob:
            r.gap("inconsistent", f"server and client terrain (.ttb) differ (the client loads {tile})")
        elif own and client_ttb != own:
            r.details.append(f"[note] the client install's System/Map/{tile} differs from the data's; "
                             "copying the import's output into the client replaces it")
            data_share, own_share = walkable_share(client_ttb), walkable_share(own)
            if data_share is not None and own_share is not None and abs(data_share - own_share) >= 0.1:
                r.notes.append(f"the client install's own {tile} is walkable on {own_share:.0%} of its tiles, the "
                               f"data's on {data_share:.0%}; copying the import's output into the client replaces it")
        share = walkable_share(client_ttb)
        if share is not None and share < 0.01:
            r.notes.append(f"the client's terrain ({tile}) is walkable on {share:.1%} of its tiles")
        elif share == 1:
            r.notes.append(f"the client's terrain ({tile}) has no blocked tiles")

    def spawn_sources(self):
        """Monster kind -> what creates it: spawn files, challenge zones, QuestRegen.bin, item
        summons, siege objects, and the minions of the bosses and field bosses created."""
        if not hasattr(self, "_sources"):
            d, src = self.d, collections.defaultdict(set)
            for s in d.spawns.values():
                for a in s["adds"]:
                    if a["object_kind"] in MONSTER_KINDS:
                        src[a["kind"]].add("spawn file")
            for c in (c for cs in d.challenge.values() for c in cs):
                src[c["kind"]].add("challenge zone")
            for q in d.quest_regen:
                src[q["kind"]].add("QuestRegen.bin")
            for k in d.item_summons:
                src[k].add("MonSummonItem.bin")
            for o in d.siege_objects:
                src[o["kind"]].add("SiegeRecall.bin")
            grown = True
            while grown:
                grown = False
                for boss, calls in d.bosses.items():
                    for k in (k for call in calls if boss in src for k in d.summon_files.get(call, ())):
                        if "boss summon" not in src[k]:
                            src[k].add("boss summon")
                            grown = True
                for boss, minion in d.field_bosses.items():
                    if boss in src and "field boss minion" not in src[minion]:
                        src[minion].add("field boss minion")
                        grown = True
            self._sources = src
        return self._sources

    def spawned_anywhere(self, kind):
        return kind in self.spawn_sources()

    # ---- expected but absent
    def absent_checks(self, n, r):
        d = self.d
        mapset = d.mapsets.get(n)
        if mapset is None:
            r.absent.append("no client map setup (Data/Script/Mapset)")
        else:
            m = re.fullmatch(r"(\d+)\.ttb", mapset.get("TILE", "").replace("../map/", ""), re.I)
            if m and int(m.group(1)) != n:
                r.notes.append(f"uses map {int(m.group(1))}'s art: its client map setup loads {mapset.get('MAP', '?')} "
                               f"and {m.group(0)}")
            model = mapset.get("MAP", "").lower()
            if model and d.client_files and model not in d.client_files:
                r.absent.append(f"client map setup names {model}, not in map.pak")
            tile = mapset.get("TILE", "").replace("../map/", "")
            if tile and d.client.find(f"System/Map/{tile}") is None:
                r.absent.append(f"client map setup names terrain {tile}, not in System/Map")
        # With a map setup the client loads its *TILE (checked above), which may be another map's.
        if mapset is None and d.client.find(f"System/Map/{n}.ttb") is None:
            r.absent.append("no client terrain (System/Map)")
        if n in self.dungeons:
            src, kinds = self.dungeons[n]
            missing = [k for k in kinds if k not in d.monsters]
            unspawned = [k for k in kinds if k in d.monsters and not self.spawned_anywhere(k)]
            r.absent.append(f"{src} summons boss monster kinds {id_list(kinds)}"
                            + (f"; not in MonsterList: {id_list(missing)}" if missing else "")
                            + (f"; spawned by no data file: {id_list(unspawned)}" if unspawned else ""))
        refs = self.code_refs.get(n, [])
        if refs:
            files = sorted({ref.split(":")[0] for ref in refs})
            r.absent.append(f"the code names this map in {plural(len(refs), 'place')} ({plural(len(files), 'file')})")
            r.details.extend(f"[code] {ref}" for ref in refs)

    # ---- data that belongs to no single map
    def global_checks(self):
        d = self.d
        placed = d.npc_ids | {int(rc["npcid"]) for rc in d.recalls if "npcid" in rc}
        unplaced = sorted(i for i in d.dialog_npcs if i is not None and i not in placed)
        if unplaced:
            self.global_gaps.append(f"NPCs with dialog in the client's Npc_Script.bin that no map places: {len(unplaced)} ({id_list(unplaced, 40)})")
        used_models = {d.monsters[k]["model"] for k in d.monsters if self.spawned_anywhere(k)}
        client_monster_models = sorted(x for x in d.paks.get("monster", ()) if x.endswith(".chx"))
        unused_models = [m for m in client_monster_models if m not in used_models]
        if client_monster_models:
            self.global_gaps.append(f"monster models (.chx) in the client's monster.pak that no spawned monster uses: "
                                    f"{len(unused_models)} of {len(client_monster_models)}")
            self.global_details.append("unused monster models: " + ", ".join(unused_models))
        unspawned = sorted(k for k in d.monsters if not self.spawned_anywhere(k))
        if unspawned:
            have_model = [k for k in unspawned if d.monsters[k]["model"] in d.client_files]
            self.global_gaps.append(f"MonsterList kinds spawned or summoned by no data file: {len(unspawned)}, of which "
                                    f"{len(have_model)} have a model in the client ({id_list(unspawned, 40)})")
            self.global_details.append("unspawned monster kinds with a client model: " + id_list(have_model, 10000))
        by_source = collections.Counter(s for kinds in self.spawn_sources().values() for s in kinds)
        self.global_details.append("monster kinds by what creates them: " + ", ".join(f"{s} {c}" for s, c in sorted(by_source.items())))
        misplaced = [k for i, k in enumerate(d.npc_rows) if k != i + 1]
        if misplaced:
            self.global_gaps.append(f"NpcList kinds not on row kind - 1, where the client looks them up "
                                    f"(CGameResourceManager::GetNpcInfo): {id_list(misplaced)}")
        bad = sorted({q["kind"] for q in d.quest_regen if q["kind"] not in d.monsters})
        if bad:
            self.global_gaps.append(f"QuestRegen.bin monster kinds not in MonsterList: {id_list(bad)}")
        for m in d.scroll_maps:
            problem = self.destination_problem(m)
            if problem:
                self.global_gaps.append(f"MapMoveScroll.bin offers {problem}")
        for rc in d.recalls:
            problem = self.destination_problem(int(rc.get("recallmap", 0)))
            if problem:
                self.global_gaps.append(f"NpcRecallInfo NPC {int(rc.get('npcid', 0))} is recalled to {problem}")
        for pattern in PER_MAP_FILES:
            have = [n for n in self.names if d.server.find(pattern.format(n))]
            name = pattern.split("/")[-1].replace("{:02d}", "NN")
            self.global_gaps.append(f"the Map server reads {name} for its map: the data has it for "
                                    + (f"map {id_list(have)}" if have else "no map"))
        for msg in d.warnings:
            self.global_gaps.append(msg)
        # Resource files the code opens that the server data doesn't have.
        wanted = set()
        for folder in CODE_DIRS:
            if folder == "[Client]LUNA":
                continue
            for path in (ROOT / folder).rglob("*.cpp"):
                for m in re.finditer(r'"\.?/?(?:system|System)[/\\]+(?:resource|Resource)[/\\]+([A-Za-z0-9_]+\.(?:bin|txt))"',
                                     path.read_bytes().decode("cp949", "replace")):
                    wanted.add(m.group(1))
        missing = sorted((w for w in wanted if d.server.find(f"Resource/{w}") is None), key=str.lower)
        if missing:
            self.global_gaps.append(f"resource files the servers open that the server data lacks: {', '.join(missing)}")

    def unnamed_terrain(self):
        out = []
        found = collections.defaultdict(set)
        for files, where in ((self.d.client, "client System/Map"), (self.d.server, "server map")):
            for rel, path in files.index.items():
                m = re.fullmatch(r"(?:system/)?map/(\d+)\.ttb", rel)
                if m and int(m.group(1)) not in self.names:
                    found[int(m.group(1))].add(f"{where}/{path.name}")
        for n in sorted(found):
            out.append(f"map {n}: terrain with no name in MapName ({', '.join(sorted(found[n]))})")
        return out


# ---------------------------------------------------------------- the server folder

def prepare_server_folder(src: Path, out: Path, maps, villages=()):
    """Import the data into <out>/server as the servers load it, and set it up to run each map's
    server alone (level 3). Levels 1 and 2 read the same folder."""
    folder = out / "server"
    if folder.exists():
        shutil.rmtree(folder)
    subprocess.run([sys.executable, str(ROOT / "tools" / "import_original_data.py"), "--from", str(src),
                    "--out", str(folder)], check=True, stdout=subprocess.DEVNULL)
    shutil.copytree(ROOT / "config" / "local" / "server", folder, dirs_exist_ok=True)
    lines_ = ["// Written by tools/map_audit.py: every named map, each run alone.",
              "1\t1\t127.0.0.1\t17000\t127.0.0.1\t17001", "2\t1\t127.0.0.1\t17100\t127.0.0.1\t17101"]
    desc = []
    for n in maps:
        lines_.append(f"3\t{n}\t127.0.0.1\t{17200 + n}\t127.0.0.1\t0")
        desc.append(f"$MAPNUM {n}\n{{\n\t*VILLAGE {int(n in villages)}\n\t*PKALLOW 0\n\t*MAXTHREAD 2\n\t*MAXQUERY 1024\n\t*AUTONOTE 0\n}}")
    (folder / "serverset" / "1" / "serverlist.txt").write_text("\n".join(lines_) + "\n")
    (folder / "serverset" / "1" / "MapServerDesc.txt").write_text("\n".join(desc) + "\n")
    (folder / "Log").mkdir(exist_ok=True)
    return folder


# ---------------------------------------------------------------- level 3: run each map's server

def run_map_server(n, folder: Path, args):
    """Start MapServer <n> in a container, wait for its MAP LOADED line, stop it. Returns a dict."""
    docker = ["docker"] + (["--context", args.docker_context] if args.docker_context else [])
    name = f"luna-map-audit-{n}"
    subprocess.run(docker + ["rm", "-f", name], capture_output=True)
    start_log = folder / "serverStart.txt"
    if start_log.exists():
        start_log.unlink()
    before = {p.name for p in (folder / "Log").iterdir()}
    subprocess.run(docker + ["run", "-d", "--name", name, "--add-host", "host.docker.internal:host-gateway",
                             "-v", f"{folder}:/luna/server", "-e", f"LUNA_DB_SERVER={args.db_server}",
                             args.image, "MapServer", str(n)], check=True, capture_output=True)
    deadline = time.time() + args.timeout
    output, state = "", "timeout"
    while time.time() < deadline:
        time.sleep(2)
        output = subprocess.run(docker + ["logs", name], capture_output=True).stdout.decode("cp949", "replace")
        if "MAP LOADED" in output:
            state = "loaded"
            break
        running = subprocess.run(docker + ["inspect", "-f", "{{.State.Running}} {{.State.ExitCode}}", name],
                                 capture_output=True, text=True).stdout.split()
        if running and running[0] == "false":
            state = f"exited with code {running[1]}"
            break
    subprocess.run(docker + ["stop", "-t", "20", name], capture_output=True)
    output = subprocess.run(docker + ["logs", name], capture_output=True).stdout.decode("cp949", "replace")
    subprocess.run(docker + ["rm", "-f", name], capture_output=True)
    steps = start_log.read_bytes().decode("cp949", "replace") if start_log.exists() else ""
    new_logs = sorted({p.name for p in (folder / "Log").iterdir()} - before)
    # The servers also write their own logs under Log/; DB_ERROR_LOG_* holds "DB INIT OK" lines on
    # a clean start, so only other lines there count.
    for log in new_logs:
        if log.startswith("DB_ERROR_LOG"):
            body = (folder / "Log" / log).read_bytes().decode("cp949", "replace")
            output += "".join(f"\n{log}: {line}" for line in body.splitlines() if line.strip() and "DB INIT OK" not in line)
    loaded = re.search(r"MAP LOADED map=(\d+) channels=(\d+) monsters=(\d+) npcs=(\d+) static_npcs=(\d+) other_objects=(\d+)", output)
    errors = [line.strip() for line in output.splitlines()
              if (re.search(r"error|fail|not found|exception|assert", line, re.I) or line.startswith("DB_ERROR_LOG"))
              and "Failed to Connect to the MS" not in line and "Failed to Connect to the Server" not in line]
    last_step = re.findall(r"[A-Za-z_>\-\.]+\([^()]*(?:\([^()]*\))?[^()]*\)", steps)
    return {"state": state, "output": output, "counts": loaded.groups() if loaded else None, "errors": errors,
            "started": "MAP SERVER START" in output, "last_step": last_step[-1] if last_step else "", "new_logs": new_logs}


def level3(audit: Audit, args, folder: Path):
    maps = [n for n in audit.reports if not args.maps or n in args.maps]
    for n in maps:
        r = audit.reports[n]
        print(f"  map {n} ({r.name})...", end="", flush=True)
        res = run_map_server(n, folder.resolve(), args)
        r.level3 = res
        (Path(args.out) / "logs").mkdir(exist_ok=True)
        (Path(args.out) / "logs" / f"map{n}.out").write_text(res["output"])
        if res["state"] != "loaded":
            where = "after reaching MAP SERVER START" if res["started"] else f"after the step {res['last_step'] or '(none)'}"
            r.gap("failing", f"the Map server {res['state']} {where}")
        else:
            _, channels, monsters, npcs, static_npcs, _ = map(int, res["counts"])
            spawn = audit.d.spawns.get(n)
            # Count only the monsters of kinds MonsterList has: level 2 reports the others.
            expected = r.counts["creatable monsters"] * max(1, channels) if spawn else 0
            if expected and monsters == 0:
                r.gap("failing", f"created no monsters; the spawn file has {r.counts['creatable monsters']} "
                      f"of known kinds (x{channels} channels)")
            elif monsters > expected and n not in audit.d.challenge_maps:
                r.gap("failing", f"created {monsters} monsters, more than the spawn file's {r.counts['creatable monsters']} of known kinds x{channels} channels")
            data_npcs = r.counts["NPCs"] + r.counts["quest NPCs"]
            if static_npcs != data_npcs:
                r.gap("failing", f"loaded {static_npcs} static NPC entries; the data has {data_npcs}")
            r.counts["server monsters"] = monsters
        for e in res["errors"]:
            r.gap("failing", "load error in the log", f"log: {e}")
        print(f" {res['state']}" + (f", {res['counts'][2]} monsters" if res["counts"] else ""))


# ---------------------------------------------------------------- reports

def mark(r: MapReport, level):
    if level == "failing" and r.level3 is None:
        return "–"
    gaps = r.gaps[level]
    return "ok" if not gaps else f"✗ {len(gaps)}"


def write_summary(audit: Audit, path: Path, ran_servers: bool):
    d, out = audit.d, []
    out.append("# Map audit")
    out.append("")
    out.append("Generated by `tools/map_audit.py` (#91); don't edit by hand. It checks every map named in `MapName` "
               "(`[CC]Header/CommonGameDefine.h`) for gaps at three levels (CONTEXT.md, \"Gap\"): **missing** data, "
               "**inconsistent** references, and **failing** to load in a Map server. Gaps are given by ID only: no "
               "names or text from the 2008 server data, which stays out of this repo. Names, positions and every "
               "broken reference are in the detailed report the script writes under `build/map-audit/`. "
               "The data checked is what `tools/import_original_data.py` writes from it, which the servers load. "
               "Notes aren't gaps; they explain what the map has instead.")
    out.append("")
    out.append(f"Server data: the 2008 Taiwan set. Last run: {datetime.date.today().isoformat()}"
               + ("." if ran_servers else ", without level 3 (`--no-servers`)."))
    out.append("")
    out.append("## Maps")
    out.append("")
    out.append("Counts: channels, spawn groups, monsters in the spawn file / created by the Map server in all its channels "
               "20 s after it started (level 3), NPCs "
               "(StaticNpc + QuestNpcList), quests starting on the map, portals out/in, login points. "
               "Marks: ok, or ✗ and the number of gaps; – not run.")
    out.append("")
    out.append("| Map | Name | Ch | Groups | Monsters | NPCs | Quests | Portals | Login | Missing | Inconsistent | Failing |")
    out.append("|---:|---|---:|---:|---:|---:|---:|---:|---:|:-:|:-:|:-:|")
    for n, r in audit.reports.items():
        c = r.counts
        monsters = str(c["monsters"]) + (f" / {c['server monsters']}" if "server monsters" in c else "")
        if c["challenge monsters"]:
            monsters += f" (+{c['challenge monsters']} challenge)"
        out.append(f"| {n} | {r.name} | {c['channels']} | {c['groups']} | {monsters} | {c['NPCs']}+{c['quest NPCs']} | "
                   f"{c['quests']} | {c['portals out']}/{c['portals in']} | {c['login points']} | "
                   f"{mark(r, 'missing')} | {mark(r, 'inconsistent')} | {mark(r, 'failing')} |")
    out.append("")
    out.append("## Gaps by map")
    out.append("")
    for n, r in audit.reports.items():
        if not any(r.gaps.values()) and not r.absent and not r.notes:
            continue
        out.append(f"### {n} {r.name}")
        out.append("")
        for level in LEVELS:
            for g in r.gaps[level]:
                out.append(f"- **{level}:** {g}")
        for a in r.absent:
            out.append(f"- **expected but absent:** {a}")
        for note in r.notes:
            out.append(f"- **note:** {note}")
        out.append("")
    out.append("## Across maps")
    out.append("")
    for g in audit.global_gaps:
        out.append(f"- {g}")
    out.append("")
    out.append("## Terrain with no map name")
    out.append("")
    out.append("Terrain files in the client or server data for map numbers `MapName` doesn't name; not audited.")
    out.append("")
    for line in audit.unnamed_terrain():
        out.append(f"- {line}")
    out.append("")
    path.write_text("\n".join(out))


def write_detail(audit: Audit, path: Path):
    out = ["Map audit, detailed report (contains 2008 server data: don't commit or publish).", ""]
    for n, r in audit.reports.items():
        out.append(f"=== map {n} {r.name}")
        out.append("counts: " + ", ".join(f"{k} {v}" for k, v in r.counts.items()))
        for level in LEVELS:
            for g in r.gaps[level]:
                out.append(f"  {level}: {g}")
        for a in r.absent:
            out.append(f"  expected but absent: {a}")
        for note in r.notes:
            out.append(f"  note: {note}")
        if r.level3:
            res = r.level3
            out.append(f"  server: {res['state']}, started={res['started']}, counts={res['counts']}, last step={res['last_step']}, new logs={res['new_logs']}")
        out.extend("  " + line for line in r.details)
        out.append("")
    out.append("=== across maps")
    out.extend(audit.global_gaps)
    out.extend(audit.global_details)
    out.append("")
    out.append("=== terrain with no map name")
    out.extend(audit.unnamed_terrain())
    path.write_text("\n".join(out), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--from", dest="src", required=True, help="server data folder (holds system/)")
    parser.add_argument("--client", required=True, help="client install (holds Data/ and System/Map/)")
    parser.add_argument("--out", default=str(ROOT / "build" / "map-audit"),
                        help="detailed report and the imported server folder (under the home folder for level 3)")
    parser.add_argument("--summary", default=str(ROOT / "docs" / "map-audit.md"))
    parser.add_argument("--no-servers", action="store_true", help="skip level 3 (running each map's server)")
    parser.add_argument("--maps", type=lambda s: {int(x) for x in s.split(",")}, help="level 3 only for these maps, e.g. 19,20")
    parser.add_argument("--image", default="luna-server")
    parser.add_argument("--docker-context", default=None, help="e.g. colima-luna")
    parser.add_argument("--db-server", default="host.docker.internal,1433")
    parser.add_argument("--timeout", type=int, default=90, help="seconds to wait for each map's MAP LOADED line")
    args = parser.parse_args()

    src, client = Path(args.src), Path(args.client)
    if not (src / "system").is_dir():
        print(f"{src}/system not found", file=sys.stderr)
        return 1
    if not (client / "Data").is_dir():
        print(f"{client}/Data not found", file=sys.stderr)
        return 1
    Path(args.out).mkdir(parents=True, exist_ok=True)
    names = map_names()
    print(f"importing {src} into {Path(args.out) / 'server'}")
    villages = village_maps(src)
    folder = prepare_server_folder(src, Path(args.out), sorted(names), villages)
    audit = Audit(Data(folder, client), names, villages)
    audit.run()
    if not args.no_servers:
        print("level 3: running each map's server")
        level3(audit, args, folder.resolve())
    write_detail(audit, Path(args.out) / "report.txt")
    write_summary(audit, Path(args.summary), not args.no_servers)
    total = {level: sum(len(r.gaps[level]) for r in audit.reports.values()) for level in LEVELS}
    print(f"{len(audit.reports)} maps: " + ", ".join(f"{v} {k}" for k, v in total.items())
          + f"; {len(audit.global_gaps)} across maps")
    print(f"-> {args.summary}, {Path(args.out) / 'report.txt'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
