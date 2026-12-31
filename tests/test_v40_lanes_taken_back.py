"""v4.0, 상허니's log of 2026-12-30 18:23: TMAP sends the lanes of a turn more than a kilometre on, takes them back after some 10 ms and
never sends them again. rghook.c (own_step) keeps such a set for its turn and shows it from 300 m on, in the routeguidance file (the
HUD's picture) and in the KOMBI's view alike; only when the set's own distance is the turn's and its lanes go the turn's way."""
import struct
import unittest

try:
    import test_rghook_issue49 as _i
    from test_rghook_lanes import tlv, lane
except ImportError:
    from tests import test_rghook_issue49 as _i
    from tests.test_rghook_lanes import tlv, lane

upd = _i.upd


def man(idx, mtype, dist, road):
    return 0x5202, (tlv(0, struct.pack('>H', 0x0F0E)) + tlv(1, struct.pack('>H', idx)) + tlv(3, bytes([mtype]))
                    + tlv(4, road.encode() + b'\0') + tlv(5, struct.pack('>I', dist)))


def lanes(idx, text, *ls):
    return 0x5204, tlv(0, struct.pack('>H', 0x0F0E)) + tlv(1, struct.pack('>H', idx)) + tlv(3, text.encode() + b'\0') + b''.join(ls)


RIGHT = (lane(0, 0, [0]), lane(1, 0, [0]), lane(2, 2, [45], hl=45))
LEFT = (lane(0, 2, [-90], hl=-90), lane(1, 0, [0]))
AHEAD = (lane(0, 2, [0], hl=0), lane(1, 2, [0], hl=0), lane(2, 0, [45]))


class TakenBack(unittest.TestCase):
    run_msgs = _i.LaneHold.run_msgs
    tearDownClass = classmethod(lambda cls: cls.tmp.cleanup())
    setUpClass = classmethod(lambda cls: _i.LaneHold.setUpClass.__func__(cls))
    setUp = _i.LaneHold.setUp

    def drive(self, text, ls, mtype=50, step=1176, at=1126, dists=(900, 400, 290, 100), after=()):
        return self.run_msgs(man(6, mtype, step, '나래동'), man(7, 1, 1703, '나래교'), upd([6, 7], at, 0, 0), lanes(1, text, *ls),
                             upd([6, 7], at, 1, 1), upd([6, 7], at, 0, 0), *[upd([6, 7], d, 0, 0) for d in dists], *after)

    SHOWN = ('0/1000/0;0/1000/0;2/45/45', ['0/1000', '0/1000', '2/45'])

    def test_shown_near_its_turn(self):
        self.assertEqual(self.drive('1.1km', RIGHT), self.SHOWN)
        self.assertEqual(self.drive('1.1km', RIGHT, dists=(900, 400)), (None, []))        # not far from it

    def test_the_last_turns_distance_first(self):
        """the lanes come before the new turn's distance: 15 m is the last one's"""
        self.assertEqual(self.drive('1.3km', LEFT, 1, 1256, 15, (1250, 700, 280))[1], ['2/-90', '0/1000'])

    def test_not_another_junctions(self):
        self.assertEqual(self.drive('879m', AHEAD, 1, 957, 957), (None, []))              # a fork 78 m before the left turn
        self.assertEqual(self.drive('1.1km', AHEAD, 1), (None, []))                       # ahead, for a left turn
        self.assertEqual(self.drive('1.1km', LEFT), (None, []))                           # left, for a right turn
        self.assertEqual(self.drive('700m', RIGHT), (None, []))                           # right, but not there
        self.assertEqual(self.drive('1km', RIGHT, at=1040), (None, []))                   # no telling where

    def test_the_phones_own_go_first_and_it_ends(self):
        two = lanes(3, '89m', lane(0, 0, [0]), lane(1, 2, [90], hl=90))
        self.assertEqual(self.drive('1.1km', RIGHT, after=(two, upd([6, 7], 80, 3, 1)))[1], ['0/1000', '2/90'])
        self.assertEqual(self.drive('1.1km', RIGHT, after=(upd([7, 8], 1700, 0, 0),)), (None, []))     # the next turn
        self.assertEqual(self.drive('1.1km', RIGHT, after=(upd([6, 7], 160, 0, 0),)), (None, []))      # driving away
        self.assertEqual(self.drive('1.1km', RIGHT, after=(upd([6, 7], 90, 0, 0, state=2),))[0], None)  # there

    # v4.3, 상허니's log of 2026-12-31 13:54:03: "다온IC", 2749 m straight on; a junction 771 m on, 1995 m before its end
    STRAIGHT = (lane(0, 2, [0], hl=0), lane(1, 2, [0], hl=0), lane(2, 0, [0]))
    ON = ['2/0', '2/0', '0/1000']
    def way(self, *dists, step=2749, mtype=3, text='771m', renumber=False, after=()):
        m = [man(6, mtype, step, '다온IC'), man(7, 3, 447, '다온TG'), upd([6, 7], 17, 0x15, 1), lanes(0x15, text, *self.STRAIGHT), upd([6, 7], 17, 0x15, 1), upd([6, 7], 17, 0, 0)]
        for i, d in enumerate(dists):
            if renumber and i == 1: m += [man(9, mtype, step - 1, '다온IC'), man(10, 3, 447, '다온TG')]
            m.append(upd([9, 10] if renumber and i else [6, 7], d, 0, 0))
        return self.run_msgs(*m, *after)[1]
    def test_a_junction_on_the_way(self):
        self.assertEqual(self.way(2749, 2500), []); self.assertEqual(self.way(2749, 2500, 2290), self.ON); self.assertEqual(self.way(2749, 2500, 2290, 2033), self.ON)
        self.assertEqual(self.way(2749, 2500, 2290, 2033, 1990), []); self.assertEqual(self.way(2749, 2290, 2100, renumber=True), self.ON)
        self.assertEqual(self.way(2749, 2290, 2400), [])                                                       # driving away
    def test_near_a_turn_only_its_own(self): self.assertEqual(self.way(900, 380, 290, 150, step=950, mtype=2), []); self.assertEqual(self.way(2749, 2100, mtype=2), self.ON)
    def test_the_phones_own_there(self):
        self.assertEqual(self.way(2749, 2200, after=(lanes(0x16, '168m', *RIGHT), upd([6, 7], 2150, 0x16, 1)))[2], '2/45')

    # v4.3, 상허니 (2026-12-31 17:17): an exit's lanes kilometres before it, shown by the phone itself
    def far(self, text, ls, *dists, road='은빛JC / 무주', mtype=50, step=9000):
        m = [man(6, mtype, step, road), man(7, 50, 1200, '하늘IC'), upd([6, 7], dists[0], 0, 0), lanes(1, text, *ls)]
        return self.run_msgs(*m, *[upd([6, 7], d, 1, 1) for d in dists])[1]
    def test_an_exits_lanes_from_2_km(self):
        self.assertEqual(self.far('6.6km', RIGHT, 6600, 6400), []); self.assertEqual(self.far('6.6km', RIGHT, 6600, 2050), [])
        self.assertEqual(self.far('6.6km', RIGHT, 6600, 1990), self.SHOWN[1]); self.assertEqual(self.far('', RIGHT, 6600, 6000), [])
    def test_a_junction_on_the_way_there_still_shows(self):
        self.assertEqual(self.far('400m', AHEAD, 6600, 6300), ['2/0', '2/0', '0/1000'])

    def test_switch(self):
        (self.cfg / 'lanes_no_hold').write_text('')
        self.assertEqual(self.drive('1.1km', RIGHT), (None, []))


if __name__ == '__main__':
    unittest.main()
