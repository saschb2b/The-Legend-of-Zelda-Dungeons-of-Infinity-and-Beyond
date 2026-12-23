"""Works out which kinds of values every expression and every variable can have, over the whole game at once."""
from kinds import ANY, BOOL, INT32, INT64, REAL, REFERENCE, STRUCT, TEXT, UNDEFINED, calculated, is_small
from parts import AN_ARRAY, UNDEFINED as UNDEFINED_PART, everything_in

remembered = {}


def rule(user, source):
    """The kinds that `user` gets from one of those that it depends on."""
    kind = getattr(user, 'kind', None)
    if kind in (None, 'local', 'global', 'static', 'member', 'lenient', 'call', 'choice', 'library', 'block'):
        return source.kinds
    if kind == 'two':
        op, a, b = user.parts
        key = op, a.kinds, is_small(a), b.kinds, is_small(b)
        if key not in remembered:
            remembered[key] = calculated(*key)
        return remembered[key]
    if kind == 'negate':  # a bool stays one, although it holds -1 then
        given = user.parts[0].kinds
        return given & (INT64 | BOOL) | (REAL if given & (REAL | BOOL | INT32 | REFERENCE) else 0)
    if kind == 'step':
        given = user.parts[2].kinds
        return given & (INT64 | TEXT) | (REAL if given & (REAL | BOOL | INT32 | REFERENCE) else 0)
    if kind == 'otherwise':
        a, b = user.parts
        return (a.kinds & ~UNDEFINED) | b.kinds
    raise ValueError(kind)


class Inference:
    """Works out the kinds of all parts and variables: whatever changes tells its users, until nothing changes any more."""

    def __init__(self, program):
        self.program, self.open = program, []
        self.owners = {}  # for the owner of a member: [(name, the part that reads it or None, its text, the value that is written or None)]
        for part, text in program.member_reads:
            if part.kind != 'own':
                self.owners.setdefault(part.parts[0], []).append((part.parts[1], part, text, None))
        for whom, name, value in program.member_writes:
            self.owners.setdefault(whom, []).append((name, None, None, value))
        self.linked = {}  # how much of an owner's kinds has been looked at

    def run(self):
        things = []
        for function in self.program.every:
            if function.is_value:
                for argument in function.arguments:
                    argument.kinds = ANY
            things += function.locals.values()
            for part in everything_in(function):
                if part.kind in ('self', 'other'):
                    part.kinds = part.parts[0].kinds
                things.append(part)
        for owner in self.owners:
            self.look_at_owner(owner)
        things += [UNDEFINED_PART, AN_ARRAY]
        self.open += [thing for thing in things if thing.users and thing.kinds]
        self.spread()
        # What no script ever sets comes from somewhere else, so it can be anything.
        both = self.program.of_structs, self.program.of_instances
        for name in {*both[0], *both[1]}:
            found = [table[name] for table in both if name in table]
            if not any(variable.writes for variable in found):
                for variable in found:
                    self.add(variable, ANY)
        for variable in self.program.globals.values():
            if not variable.writes:
                self.add(variable, ANY)
        self.spread()
        # A struct can come from a save, and there an int64 has become a real.
        for variable in self.program.of_structs.values():
            if variable.kinds & INT64:
                self.add(variable, REAL)
        self.spread()

    def spread(self):
        while self.open:
            source = self.open.pop()
            for user in source.users or ():
                self.add(user, rule(user, source))

    def add(self, thing, kinds):
        new = thing.kinds | kinds
        if new != thing.kinds:
            thing.kinds = new
            if thing in self.owners:
                self.look_at_owner(thing)
            if thing.users:
                self.open.append(thing)

    def look_at_owner(self, owner):
        """A member is one variable for all structs and another one for all instances."""
        before, now = self.linked.get(owner, 0), owner.kinds if owner.kind not in ('self', 'other') else owner.parts[0].kinds
        self.linked[owner] = now
        for kinds in (STRUCT, ANY & ~STRUCT & ~UNDEFINED):
            if not now & kinds or before & kinds:
                continue
            for name, part, text, value in self.owners[owner]:
                variable = self.program.member_variable(name, kinds == STRUCT)
                if part:
                    self.connect(variable, part)
                    if part.kind == 'member':
                        variable.read_at = variable.read_at or (text, part)
                else:
                    self.connect(value, variable)
                    variable.writes += 1

    def connect(self, source, user):
        if source.users is None:
            source.users = [user]
        else:
            source.users.append(user)
        self.add(user, rule(user, source))
