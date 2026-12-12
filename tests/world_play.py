"""Plays on the servers: two GM characters use the GM commands, items, monsters, skills, shops,
a party, a trade, a stall and teleports, log out and come back. It is there to run as much code of
SR_GameServer and SR_ShardManager as possible, not to judge the game rules.

  python tests/world_play.py --id gm [--results file] [--log packets.txt] ...

--id is the account of the first player, the second one uses <id>1. Both need the GM level 5
(sec_content, the security group of SR_GM_Lvl5 and _PrivilegedIP in the account database). Every
step prints the first bytes of the answer; --results writes them to a file, so the runs of two
builds (x86 / x64, old / new compiler) can be compared. A step that gets no answer at all or a
lost connection is a failure; a refusal ("02 ..") is an answer.
"""
import struct, sys, threading, time

import world_client as wc

HP_POTION, MP_POTION, RETURN_SCROLL, ARROWS = 4, 11, 61, 62
SWORD, SHIELD, ARMOR, RING, HORSE, RECIPE = 71, 251, 3637, 1799, 2137, 3675
COS_HORSE = 2191
MANGNYANG, TIGER, TIGER_GIRL = 1933, 1947, 1954
NPC_SMITH, NPC_POTION, NPC_WAREHOUSE, NPC_STABLE = 2003, 2005, 2013, 2009
NPC_BIGMAN, NPC_SPECIAL = 2040, 2010
MASTERY_SWORD, MASTERY_FIRE = 257, 275
SKILL_SMASH, SKILL_FIRE_IMBUE, SKILL_FIRE_SHIELD = 3, 124, 127
FIELD = (24232, 122.3, 129.7, 932.4)       # region and place of Mangyangs


def type_id(a, b, c, d):
    return a << 2 | b << 5 | c << 7 | d << 11


class Player(wc.Client):
    def __init__(self, args, number, log):
        wc.Client.__init__(self, args, number, log)
        self.results = []
        self.spawns = []
        self.bag = {}
        self.gone = set()
        self.beat = 0
        self.region = 0
        self.arrived = 0
        self.character = b''

    # -- answers -------------------------------------------------------------------------------
    def on_message(self, opcode, data):
        if opcode in (0x3015, 0x3019, 0x3017):
            self.spawns.append(data)
        elif opcode == 0x3016:
            self.gone.add(struct.unpack_from('<I', data)[0])
        elif opcode == 0xB034 and data[:1] == b'\x01':
            self.on_storage(data)
        elif opcode == 0x34B5:
            # the place is gone: acknowledged, the new one comes with 0x3013
            self.agent.send(0x34B6)
        elif opcode == 0x3013:
            self.character = data
        elif opcode == 0x3020:
            self.uid = struct.unpack_from('<I', data)[0]
            at = self.character.find(struct.pack('<I', self.uid))
            self.region = struct.unpack_from('<H', self.character, at + 4)[0]
            self.arrived = len(self.spawns)
            self.agent.send(0x3012)
            self.agent.send(0x750E)
            self.entered = True

    def on_storage(self, data):
        if data[1] in (0x06, 0x0E, 0x1C) and data[2] != 0xFE:
            # {1, operation, slot, rent DWORD, RefItemID, ...}
            self.bag[data[2]] = struct.unpack_from('<I', data, 7)[0]

    def pump(self, seconds):
        end = time.time() + seconds
        while True:
            if time.time() > self.beat:
                self.agent.send(0x2002)
                self.beat = time.time() + 5
            left = end - time.time()
            if left <= 0:
                return
            m = self.agent.recv(min(left, 1.0))
            if m:
                self.on_message(*m)

    def wait(self, test, seconds):
        end = time.time() + seconds
        while time.time() < end:
            value = test()
            if value:
                return value
            self.pump(0.1)
        return None

    def ask(self, name, opcode, data, *answers, secret=False, timeout=8, show=4, need=True):
        self.agent.send(opcode, data, secret)
        end = time.time() + timeout
        while time.time() < end:
            m = self.agent.recv(max(0.05, end - time.time()))
            if not m:
                break
            self.on_message(*m)
            if m[0] in answers:
                self.result(name, '%04X %s' % (m[0], m[1][:show].hex(' ')))
                return m[1]
        self.result(name, 'no answer')
        if need:
            raise wc.Failed('%s: no answer' % name)
        return b''

    def result(self, name, text):
        self.results.append((self.id, name, text))
        print('[%s] %-28s %s' % (self.id, name, text), flush=True)

    def gm(self, name, command, data=b'', **more):
        return self.ask('GM %d %s' % (command, name), 0x7010, struct.pack('<H', command) + data,
                        0xB010, **more)

    # -- objects -------------------------------------------------------------------------------
    def find(self, ref, since=0, skip=()):
        """The game ID of an object with this reference ID in the spawn packets: the reference ID,
        the level of an item or nothing, the game ID and the region (near the own one)."""
        for data in self.spawns[since:]:
            at = -1
            while True:
                at = data.find(struct.pack('<I', ref), at + 1)
                if at < 0:
                    break
                for gap in (4, 5):
                    if len(data) < at + gap + 6:
                        continue
                    uid, region = struct.unpack_from('<IH', data, at + gap)
                    if uid and uid not in skip and abs((region & 255) - (self.region & 255)) < 3 \
                            and abs((region >> 8) - (self.region >> 8)) < 3:
                        return uid
        return None

    def slot_of(self, ref):
        for slot, item in sorted(self.bag.items()):
            if item == ref:
                return slot
        return None

    # -- the script ----------------------------------------------------------------------------
    def come(self):
        self.login()
        self.choose()
        self.enter()
        self.pump(3)

    def drop_and_take(self, ref, count, name):
        since = len(self.spawns)
        self.gm('drop ' + name, 7, struct.pack('<IB', ref, count))
        uid = self.wait(lambda: self.find(ref, since), 5)
        if not uid:
            self.result('spawn of ' + name, 'not seen')
            return
        have = dict(self.bag)
        self.agent.send(0x7074, struct.pack('<BBBI', 1, 2, 1, uid))
        taken = self.wait(lambda: self.bag != have, 8)
        self.result('pick up ' + name, 'in the bag' if taken else 'not picked up')

    def hunt(self):
        """To the field: a monster in the town is taken away at once."""
        self.teleport('move to the field', 16, struct.pack('<HfffH', *(FIELD + (1,))))

    def monsters(self):
        since = len(self.spawns)
        self.gm('summon 3 monsters', 6, struct.pack('<IBB', MANGNYANG, 3, 1))
        killed = []
        for how in ('attack', 'GM damage', 'GM kill'):
            uid = self.wait(lambda: self.find(MANGNYANG, since, killed), 5)
            if not uid:
                self.result('monster for ' + how, 'not seen')
                continue
            killed.append(uid)
            if how == 'attack':
                self.ask('select monster', 0x7045, struct.pack('<I', uid), 0xB045, show=1)
                self.agent.send(0x7074, struct.pack('<BBBI', 1, 1, 1, uid))
                before = self.agent.seen.get(0xB070, 0)
                hit = self.wait(lambda: self.agent.seen.get(0xB070, 0) > before, 8)
                self.result('attack', 'skill started' if hit else 'nothing')
                self.pump(6)
                self.agent.send(0x7074, b'\x02')
            else:
                self.gm(how, 20, struct.pack('<IB', uid, how == 'GM kill'), need=False)
            self.pump(1)

    def unique(self):
        """A unique monster: broadcast, party of spawned monsters, many dropped items."""
        since = len(self.spawns)
        self.gm('summon a unique', 6, struct.pack('<IBB', TIGER_GIRL, 1, 0))
        uid = self.wait(lambda: self.find(TIGER_GIRL, since), 5)
        if uid:
            self.gm('kill the unique', 20, struct.pack('<IB', uid, 0))
            self.pump(4)
        else:
            self.result('unique', 'not seen')

    def skills(self):
        for i in range(5):
            self.ask('sword mastery', 0x70A2, struct.pack('<IB', MASTERY_SWORD, 1), 0xB0A2)
            self.ask('fire mastery', 0x70A2, struct.pack('<IB', MASTERY_FIRE, 1), 0xB0A2)
        for name, skill in (('smash', SKILL_SMASH), ('imbue', SKILL_FIRE_IMBUE),
                            ('fire shield', SKILL_FIRE_SHIELD)):
            self.ask('learn ' + name, 0x70A1, struct.pack('<I', skill), 0xB0A1)
        self.ask('strength', 0x7050, b'', 0xB050)
        self.ask('intelligence', 0x7051, b'', 0xB051)
        self.ask('cast imbue', 0x7074, struct.pack('<BBIB', 1, 4, SKILL_FIRE_IMBUE, 0),
                 0xB070, 0xB074, show=2)
        since = len(self.spawns)
        self.gm('summon a target', 6, struct.pack('<IBB', TIGER, 1, 0))
        uid = self.wait(lambda: self.find(TIGER, since), 5)
        if uid:
            self.ask('cast smash', 0x7074, struct.pack('<BBIBI', 1, 4, SKILL_SMASH, 1, uid),
                     0xB070, 0xB074, show=2)
            self.pump(4)
            self.gm('kill the target', 20, struct.pack('<IB', uid, 1), need=False)

    def items(self):
        for ref, count, name in ((HP_POTION, 20, 'HP potions'), (MP_POTION, 20, 'MP potions'),
                                 (RETURN_SCROLL, 3, 'return scrolls'), (SWORD, 5, 'sword +5'),
                                 (SHIELD, 3, 'shield +3'), (ARMOR, 2, 'armour +2'),
                                 (RING, 1, 'ring'), (ARROWS, 50, 'arrows'), (HORSE, 1, 'horse'),
                                 (RECIPE, 5, 'elixirs')):
            self.drop_and_take(ref, count, name)
        for ref, to, name in ((SWORD, 6, 'sword'), (SHIELD, 7, 'shield'), (ARMOR, 1, 'armour'),
                              (RING, 11, 'ring')):
            slot = self.slot_of(ref)
            if slot is not None:
                self.ask('equip ' + name, 0x7034, struct.pack('<BBBH', 0, slot, to, 0), 0xB034)
        for ref, kind, name in ((HP_POTION, type_id(3, 3, 1, 1), 'HP potion'),
                                (MP_POTION, type_id(3, 3, 1, 2), 'MP potion')):
            slot = self.slot_of(ref)
            if slot is not None:
                self.ask('use ' + name, 0x704C, struct.pack('<BH', slot, kind), 0xB04C,
                         secret=True, show=2)
        slot = self.slot_of(HP_POTION)
        if slot is not None:
            self.ask('split a stack', 0x7034, struct.pack('<BBBH', 0, slot, 40, 5), 0xB034)
            self.ask('drop the part', 0x7034, struct.pack('<BB', 7, 40), 0xB034)

    def ride(self):
        """A horse from its scroll: mounted, ridden, dismounted, sent away."""
        slot = self.slot_of(HORSE)
        if slot is None:
            return
        since = len(self.spawns)
        self.ask('use the horse scroll', 0x704C, struct.pack('<BH', slot, type_id(3, 3, 3, 2)),
                 0xB04C, secret=True, show=2)
        horse = self.wait(lambda: self.find(COS_HORSE, since), 6)
        if horse:
            self.pump(1)
            self.ask('dismount', 0x70CB, struct.pack('<BI', 0, horse), 0xB0CB, show=1, need=False)
            self.pump(1)
            self.ask('mount', 0x70CB, struct.pack('<BI', 1, horse), 0xB0CB, show=1, need=False)
            self.ask('send the horse away', 0x70C6, struct.pack('<I', horse), 0xB0C6, show=1,
                     need=False)
        else:
            self.result('horse', 'not seen')

    def reinforce(self):
        sword = 6
        for n in range(3):
            slot = self.slot_of(RECIPE)
            if slot is not None:
                self.ask('reinforce', 0x7150, struct.pack('<BBBBB', 2, 3, 2, sword, slot), 0xB150,
                         show=1, need=False, timeout=12)
                self.pump(1)

    def go_to(self, ref, name):
        """To the NPC (GM command 31), then select it."""
        code = {NPC_SMITH: 'NPC_CH_SMITH', NPC_POTION: 'NPC_CH_POTION', NPC_STABLE: 'NPC_CH_HORSE',
                NPC_WAREHOUSE: 'NPC_CH_WAREHOUSE_M', NPC_BIGMAN: 'NPC_CH_BIGMAN',
                NPC_SPECIAL: 'NPC_CH_SPECIAL'}[ref]
        self.teleport('to the ' + name, 31, wc.string(code))
        uid = self.wait(lambda: self.find(ref, self.arrived), 6)
        if not uid:
            self.result(name, 'not seen')
            return None
        self.ask('select ' + name, 0x7045, struct.pack('<I', uid), 0xB045, show=1)
        return uid

    def teleport(self, name, command, data=b''):
        self.entered = False
        self.gm(name, command, data, show=3)
        if self.wait(lambda: self.entered, 4):
            self.pump(1.5)
            self.result(name, 'in the new place')
        self.pump(1)

    def shops(self):
        uid = self.go_to(NPC_POTION, 'potion merchant')
        if uid:
            self.ask('open shop', 0x7046, struct.pack('<IB', uid, 1), 0xB046)
            slot = self.slot_of(MP_POTION)
            if slot is not None:
                self.ask('sell potions', 0x7034, struct.pack('<BBHI', 9, slot, 2, uid), 0xB034)
            self.ask('buy potions', 0x7034, struct.pack('<BBBHI', 8, 0, 0, 3, uid), 0xB034)
            self.ask('close shop', 0x704B, struct.pack('<I', uid), 0xB04B)
        uid = self.go_to(NPC_SMITH, 'smith')
        if uid:
            self.ask('repair all', 0x703F, struct.pack('<I', uid), 0xB03F, need=False)
        uid = self.go_to(NPC_WAREHOUSE, 'warehouse')
        if uid:
            self.ask('open storage', 0x703C, struct.pack('<IB', uid, 0), 0xB03C, 0x3047, 0x3049)
            self.ask('warehouse talk', 0x7046, struct.pack('<IB', uid, 3), 0xB046)
            slot = self.slot_of(HP_POTION)
            if slot is not None:
                self.ask('item to the storage', 0x7034,
                         struct.pack('<BBBI', 2, slot, 0, uid), 0xB034)
                self.ask('item from the storage', 0x7034,
                         struct.pack('<BBBI', 3, 0, 42, uid), 0xB034)
            self.ask('leave the storage', 0x704B, struct.pack('<I', uid), 0xB04B)
        for npc, name in ((NPC_BIGMAN, 'quest NPC'), (NPC_SPECIAL, 'special merchant')):
            uid = self.go_to(npc, name)
            if uid:
                talk = self.ask('talk to the ' + name, 0x7046, struct.pack('<IB', uid, 2),
                                0x30D4, 0xB046, need=False)
                if talk[:1] == b'\x01':
                    self.pump(1)
                for choice in (5, 5):
                    self.agent.send(0x70D4, struct.pack('<B', choice))
                    self.pump(1)
                self.ask('end the talk', 0x704B, struct.pack('<I', uid), 0xB04B, need=False)

    def commands(self):
        me = wc.string(self.char_name)
        self.gm('find player', 1, me)
        self.gm('statistics', 4, show=3)
        self.gm('character data', 5, me)
        self.gm('who', 26, me)
        self.gm('event daemon', 22, wc.string('NoSuchJob'))
        self.gm('trigger', 55, wc.string('NO_SUCH_TRIGGER'))
        self.gm('unknown player', 1, wc.string('NoSuchPlayer'), need=False)
        self.gm('invincible', 15)
        self.gm('invincible off', 15)

    def travel(self):
        # Donwhang, Hotan, Samarkand, Constantinople and back
        for name, region in (('Donwhang', 23687), ('Hotan', 23601), ('Constantinople', 26959)):
            self.teleport('move to ' + name, 16,
                          struct.pack('<HfffH', region, 1000.0, 100.0, 1000.0, 1))
        self.teleport('back to the town', 2)

    def choose(self):
        wc.Client.choose(self)
        self.char_name = self.args.name + (str(self.number) if self.number else '')


def together(a, b):
    """Two players in one place: party, then in the town trade, stall and whisper."""
    a.hunt()
    b.teleport('to the other player', 8, wc.string(a.char_name))
    for p in (a, b):
        p.pump(1)
    a.agent.send(0x7060, struct.pack('<IB', b.uid, 3))
    asked = b.wait(lambda: b.agent.seen.get(0x3080), 6)
    b.result('party question', 'asked' if asked else 'nothing')
    if asked:
        b.agent.send(0x3080, b'\x01\x01')
        a.ask('party', 0x2002, b'', 0xB060, 0x3065, need=False)
        b.pump(1)
        a.ask('party chat', 0x7025, struct.pack('<BBH', 4, 1, 2) + 'hi'.encode('utf-16-le'),
              0xB025)
        a.unique()
        b.pump(1)
        b.agent.send(0x7061)
        b.pump(2)
        a.pump(1)
    a.teleport('back to the town', 2)
    b.teleport('after the other player', 8, wc.string(a.char_name))
    before = b.agent.seen.get(0x3080, 0)
    a.agent.send(0x7081, struct.pack('<I', b.uid))
    asked = b.wait(lambda: b.agent.seen.get(0x3080, 0) > before, 6)
    b.result('trade question', 'asked' if asked else 'nothing')
    if asked:
        b.agent.send(0x3080, b'\x01\x01')
        a.pump(2)
        slot = a.slot_of(RETURN_SCROLL)
        if slot is not None:
            a.ask('item into the trade', 0x7034, struct.pack('<BB', 4, slot), 0xB034)
        a.ask('trade confirmed', 0x7082, b'', 0xB082)
        b.ask('trade confirmed', 0x7082, b'', 0xB082)
        a.agent.send(0x7083)
        b.agent.send(0x7083)
        a.pump(2)
        b.pump(2)
    title = 'stall'.encode('utf-16-le')
    a.ask('open a stall', 0x70B1, struct.pack('<H', 5) + title, 0xB0B1, need=False)
    b.ask('enter the stall', 0x70B3, struct.pack('<I', a.uid), 0xB0B3, need=False)
    b.ask('leave the stall', 0x70B5, b'', 0xB0B5, need=False)
    a.ask('close the stall', 0x70B2, b'', 0xB0B2, need=False)
    a.ask('whisper', 0x7025, struct.pack('<BB', 2, 1) + wc.string(b.char_name)
          + struct.pack('<H', 2) + 'hi'.encode('utf-16-le'), 0xB025)


def main():
    p = wc.parser()
    p.add_argument('--results')
    a = p.parse_args()
    log = open(a.log, 'w') if a.log else None
    players = [Player(a, 0, log), Player(a, 1, log)]
    failed = 0

    def step(function, *args):
        nonlocal failed
        try:
            function(*args)
            return True
        except (wc.Failed, OSError, struct.error) as e:
            failed += 1
            print('FAILED in %s: %s' % (function.__name__, e), flush=True)
            return False

    first, second = players
    for n in range(a.rounds):
        if not all([step(p.come) for p in players]):
            break
        stop = threading.Event()

        def idle():
            while not stop.is_set():
                try:
                    second.pump(0.5)
                except (wc.Failed, OSError):
                    return
        t = threading.Thread(target=idle)
        t.start()
        alive = all(step(f) for f in (first.commands, first.items, first.hunt, first.ride, first.monsters, first.unique,
                                      first.skills, first.reinforce, first.shops))
        stop.set()
        t.join()
        alive = alive and step(together, first, second) and step(first.travel)
        if not alive:
            break
        for p in players:
            step(p.leave)
    if log:
        log.close()
    if a.results:
        with open(a.results, 'w') as f:
            for p in players:
                for line in p.results:
                    f.write('%s | %s | %s\n' % line)
    print('%d results, %d failed' % (sum(len(p.results) for p in players), failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
