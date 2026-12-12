"""Goes through lists of reference IDs on the running servers: drops, takes and uses items, calls
and fights monsters, casts skills, talks to NPCs. For finding code that only breaks at run time
(an offset of the x86 layout, a pointer cut to 32 bits).

  python tests/world_survey.py --id gm [--items-file f] [--monsters-file f]
                               [--skills-file f] [--npcs-file f] [--results file] ...

One ID per line, the first field of "ID | ...". The lines of the items have the fields ID, _,
TypeID2, TypeID3, TypeID4, CashItem, those of the skills ID, ReqCast_Weapon1, of the NPCs ID,
CodeName128. The account needs the rights of world_play.py, the character its skills, level and
gold from the database. Every step prints the answer of the server; a failure is a lost connection
after which the player does not get in again.
"""
import struct, sys, time

import world_client as wc
from world_play import ARROWS, Player, TIGER, type_id

WEAPONS = {2: 71, 4: 143, 6: 215}       # ReqCast_Weapon1: sword, spear, bow (of the first degree)


def lines(path):
    with open(path) as f:
        for line in f:
            if line.strip():
                yield [x.strip() for x in line.split('|')]


class Surveyor(Player):
    def survey(self, path, before, one):
        if before:
            before()
        for fields in lines(path):
            try:
                one(fields)
            except (wc.Failed, OSError) as e:
                # Some answers of the server are a disconnection: in again, or the end of it.
                self.result('lost with ' + fields[0], str(e))
                self.agent.close()
                time.sleep(4)
                self.come()
                if before:
                    before()

    def take(self, ref, count):
        """Drops the item and picks it up; its slot."""
        since = len(self.spawns)
        self.agent.send(0x7010, struct.pack('<HIB', 7, ref, count))
        uid = self.wait(lambda: self.find(ref, since), 3)
        if not uid:
            return None
        old = dict(self.bag)
        self.agent.send(0x7074, struct.pack('<BBBI', 1, 2, 1, uid))
        self.wait(lambda: self.bag != old, 4)
        for slot, item in self.bag.items():
            if item == ref and old.get(slot) != item:
                return slot
        return None

    def one_item(self, fields):
        ref, kinds = int(fields[0]), [int(x) for x in fields[2:6]]
        name = 'item %d (3 %d %d %d)' % (ref, *kinds[:3])
        slot = self.take(ref, 1 if kinds[0] != 3 else 3)
        if slot is None:
            self.result(name, 'not in the bag')
            return
        if kinds[0] == 1:
            for to in range(13):
                data = self.ask(name + ' to slot %d' % to, 0x7034,
                                struct.pack('<BBBH', 0, slot, to, 0), 0xB034, need=False)
                if data[:1] == b'\x01':
                    self.ask(name + ' back', 0x7034, struct.pack('<BBBH', 0, to, slot, 0),
                             0xB034, need=False)
                    break
        elif kinds[0] == 3:
            self.ask(name + ' use', 0x704C,
                     struct.pack('<BH', slot, kinds[3] | type_id(3, *kinds[:3])), 0xB04C,
                     secret=True, show=3, need=False)
            self.pump(0.5)
        self.agent.send(0x7034, struct.pack('<BB', 7, slot))
        self.pump(0.5)
        self.bag.pop(slot, None)

    def one_monster(self, fields):
        n = int(fields[0])
        ref = int(fields[0])
        since = len(self.spawns)
        self.gm('monster %d' % ref, 6, struct.pack('<IBB', ref, 1, n % 8), need=False)
        uid = self.wait(lambda: self.find(ref, since), 1.5)
        if not uid:
            self.result('monster %d' % ref, 'not seen')
            return
        self.agent.send(0x7074, struct.pack('<BBBI', 1, 1, 1, uid))
        self.pump(2.5)
        self.gm('kill %d' % ref, 20, struct.pack('<IB', uid, n % 2), need=False, timeout=2)
        self.agent.send(0x7053, b'\x02')

    def arm(self):
        self.hunt()
        self.hand = self.target = None
        self.slots = {}
        for weapon, ref in WEAPONS.items():
            self.slots[weapon] = self.take(ref, 0)
        self.arrows = self.take(ARROWS, 250)

    def one_skill(self, fields):
        skill, weapon = int(fields[0]), int(fields[1])
        if weapon in self.slots and weapon != self.hand and self.slots[weapon] is not None:
            for _ in range(8):          # refused while the last skill is still running
                data = self.ask('weapon %d' % weapon, 0x7034,
                                struct.pack('<BBBH', 0, self.slots[weapon], 6, 0), 0xB034,
                                need=False)
                if data[:1] == b'\x01':
                    self.hand = weapon
                    break
                self.agent.send(0x7074, b'\x02')
                self.pump(1.5)
            if weapon == 6 and self.arrows is not None:
                self.ask('arrows', 0x7034, struct.pack('<BBBH', 0, self.arrows, 7, 0), 0xB034,
                         need=False)
        if not self.target or self.target in self.gone:
            since = len(self.spawns)
            self.agent.send(0x7010, struct.pack('<HIBB', 6, TIGER, 1, 4))
            self.target = self.wait(lambda: self.find(TIGER, since), 3)
        for kind, to in (('at the monster', struct.pack('<BI', 1, self.target or 0)),
                         ('on the player', struct.pack('<BI', 1, self.uid)),
                         ('alone', b'\0')):
            data = self.ask('skill %d %s' % (skill, kind), 0x7074,
                            struct.pack('<BBI', 1, 4, skill) + to, 0xB074, 0xB070, show=2,
                            need=False, timeout=2)
            self.pump(0.7)
            if data[:1] == b'\x01':
                break
        self.agent.send(0x7053, b'\x02')

    def one_npc(self, fields):
        ref, code = int(fields[0]), fields[1]
        self.entered = False
        self.gm('to ' + code, 31, wc.string(code), need=False, timeout=3)
        if not self.wait(lambda: self.entered, 2):
            return
        uid = self.wait(lambda: self.find(ref, self.arrived), 3)
        if not uid:
            self.result(code, 'not seen')
            return
        self.ask(code + ' select', 0x7045, struct.pack('<I', uid), 0xB045, show=2, need=False)
        for kind in (2, 1):
            data = self.ask(code + ' talk %d' % kind, 0x7046, struct.pack('<IB', uid, kind),
                            0xB046, need=False, timeout=3)
            if data[:1] != b'\x01':
                continue
            for answer in (5, 5, 6, 5) if kind == 2 else ():
                self.agent.send(0x70D4, struct.pack('<B', answer))
                self.pump(0.4)
            self.ask(code + ' end', 0x704B, struct.pack('<I', uid), 0xB04B, need=False,
                     timeout=3)


def main():
    p = wc.parser()
    for name in ('items', 'monsters', 'skills', 'npcs'):
        p.add_argument('--%s-file' % name)
    p.add_argument('--results')
    a = p.parse_args()
    log = open(a.log, 'w') if a.log else None
    player = Surveyor(a, 0, log)
    failed = 0
    try:
        player.come()
        for name, before, one in (('items', None, player.one_item),
                                  ('monsters', player.hunt, player.one_monster),
                                  ('skills', player.arm, player.one_skill),
                                  ('npcs', None, player.one_npc)):
            if getattr(a, name + '_file'):
                player.survey(getattr(a, name + '_file'), before, one)
        player.leave()
    except (wc.Failed, OSError, struct.error) as e:
        failed = 1
        print('[%s] FAILED: %s' % (a.id, e), flush=True)
    if a.results:
        with open(a.results, 'w') as f:
            for line in player.results:
                f.write('%s | %s\n' % line[1:])
    print('%d results, %d failed' % (len(player.results), failed))
    return failed


if __name__ == '__main__':
    sys.exit(main())
