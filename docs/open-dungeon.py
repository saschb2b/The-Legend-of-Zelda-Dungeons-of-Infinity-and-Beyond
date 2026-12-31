"""Paper model for OPEN-DUNGEON.md. No game, SDK, network or time measurements."""


def traffic(count, rooms, dedicated=False):
    # Round-robin, hero 0 hosts unless a separate process sends to everyone.
    recipients = range(0 if dedicated else 1, count)
    others = sum(i != j and i % rooms == j % rooms for i in recipients for j in range(count))
    bytes_per_second = (48 * len(recipients) + 24 * others) * 20
    return others, bytes_per_second


class Row:
    """One room, one chest and one run at a time. Numbers stand for player IDs."""

    def __init__(self):
        self.seats = {}
        self.inside = set()
        self.open = False
        self.claims = set()
        self.owner = None

    def join(self, player):
        if player in self.seats.values():
            return False
        for place in range(32):
            if place not in self.seats:
                self.seats[place] = player
                if self.owner is None:
                    self.owner = player
                return True
        return False

    def leave(self, place):
        self.inside.discard(self.seats.pop(place))
        if not self.seats:
            self.__init__()  # last departure ends the run

    def chest(self, sender, place, player):
        if sender != self.owner or self.seats.get(place) != player:
            return False
        if not self.open or player not in self.inside or player in self.claims:
            return False
        self.claims.add(player)
        return True


def try_run(count, clean):
    row = Row()
    for player in range(count):
        assert row.join(player)
        row.inside.add(player)
    if count == 32:
        assert not row.join(32)
    assert not row.chest(0, 0, 0)
    row.open = True  # last torch
    for player in range(count):
        assert row.chest(0, player, player)
    row.inside.clear()  # everyone walks out
    row.leave(1)
    assert row.join(32) and row.seats[1] == 32
    row.inside.add(32)
    agreed = row.claims.copy()
    assert row.chest(0, 1, 32)  # newcomer can still open it
    if clean:
        agreed = row.claims.copy()  # the last change reached the successor
    row.leave(0)
    row.owner = 2  # assume the service has confirmed a new owner
    row.claims = agreed
    assert not row.chest(0, 1, 32)  # old host
    assert row.chest(2, 1, 32) == (not clean)  # replay only after rollback
    assert not row.chest(2, 1, 32)
    assert row.join(1) and row.seats[0] == 1
    row.inside.add(1)
    assert not row.chest(2, 0, 1)  # same player, different seat
    assert row.claims == set(range(count)) | {32}
    for place in list(row.seats):
        if place != 2:
            row.leave(place)
    assert row.open and row.claims  # one left
    row.leave(2)
    assert row.join(1) and not row.open and not row.claims


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Run without -O to check the scenarios.')
    print('heroes | other heroes sent (one / spread) | host bytes/s (one / spread)')
    for n in (4, 8, 16, 32):
        try_run(n, clean=True)
        try_run(n, clean=False)
        crowded, one = traffic(n, 1)
        spread, many = traffic(n, 12)
        assert crowded == (n - 1) ** 2
        print(f'{n:6} | {crowded:16} / {spread:6}          | {one:9} / {many:6}')
    print('32 together, dedicated bytes/s', traffic(32, 1, dedicated=True)[1])
    print('Full row, replacement, reconnect, handoff, rollback and last exit passed.')
