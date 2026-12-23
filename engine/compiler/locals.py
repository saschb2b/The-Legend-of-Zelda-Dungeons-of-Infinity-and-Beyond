"""Local variables: which of them may be read before they are set, and where C++ declares them.

In GML a local variable belongs to the whole function. In C++ it is declared where it gets its first value, if everything that uses it
stands behind that in the same block. `for (var i = 0; …)` twice in a row makes two variables."""
from parts import parts_of


def used_in(part):
    """The local variables that occur in a part."""
    if part.locals is None:
        found = {part.parts[0]} if part.kind == 'local' else {part.parts[1]} if part.kind == 'try' and part.parts[1] else set()
        for inner in parts_of(part):
            found |= used_in(inner)
        part.locals = found
    return part.locals


class Assignment:
    """Follows the paths through a function and marks the variables that are read without having been set for certain."""

    def __init__(self):
        self.unsure = set()

    def read(self, part, known):
        if part.locals is not None and not part.locals:
            return
        if part.kind == 'local':
            if part.parts[0] not in known:
                self.unsure.add(part.parts[0])
            return
        for inner in parts_of(part):
            self.read(inner, known)

    def block(self, part, known):
        """What is set after a block, None if nothing behind it is reached."""
        known = set(known)
        for statement in part.parts[0]:
            after = self.statement(statement, known)
            if after is None:
                return None
            known = after
        return known

    def write(self, target, known):
        """`target` gets a value. An array comes into being when something is written into it."""
        if target.kind == 'element':
            self.read(target.parts[1], known)
            return self.write(target.parts[0], known)
        if target.kind == 'local':
            return known | {target.parts[0]}
        self.read(target, known)
        return known

    def statement(self, s, known):
        kind, parts = s.kind, s.parts
        if kind == 'set':
            self.read(parts[1], known)
            return self.write(parts[0], known)
        if kind == 'change':
            self.read(parts[1], known)
            self.read(parts[2], known)
            return known
        if kind == 'block':
            return self.block(s, known)
        if kind == 'if':
            self.read(parts[0], known)
            yes, no = self.block(parts[1], known), self.block(parts[2], known) if parts[2] else known
            return no if yes is None else yes if no is None else yes & no
        if kind in ('while', 'repeat', 'with'):
            self.read(parts[0], known)
            self.block(parts[1], known)
            return known
        if kind == 'until':
            after = self.block(parts[0], known)
            self.read(parts[1], known if after is None else after)
            return known if after is None or leaves_early(parts[0]) else after
        if kind == 'for':
            start, test, step, body = parts
            if start:
                known = self.block(start, known) or known
            if test:
                self.read(test, known)
            after = self.block(body, known)
            if step:
                self.block(step, known if after is None or leaves_early(body) else after)
            return known
        if kind == 'switch':
            return self.switch(s, known)
        if kind == 'try':
            after = self.block(parts[0], known)
            if parts[2] is None:
                return known
            caught = self.block(parts[2], known | ({parts[1]} if parts[1] else set()))
            return after if caught is None else caught if after is None else after & caught
        for part in parts_of(s):
            self.read(part, known)
        return None if kind in ('return', 'throw', 'break', 'continue') else known

    def switch(self, s, known):
        value, cases = s.parts
        self.read(value, known)
        ends, falls = [], None
        for case, body in cases:
            if case:
                self.read(case, known)
            falls = self.block(body, known if falls is None else known & falls)
            if falls is None and leaves_early(body, only_break=True):
                ends.append(known if contains_inner_break(body) else self.until_break(body, known))
        if falls is not None:
            ends.append(falls)
        if not any(case is None for case, _ in cases):
            ends.append(known)
        ends = [e for e in ends if e is not None]
        return set.intersection(*map(set, ends)) if ends else None

    def until_break(self, body, known):
        """What a case has set when it comes to the `break` at its end."""
        known = set(known)
        for statement in body.parts[0]:
            if statement.kind == 'break':
                return known
            if statement.kind == 'block':
                return self.until_break(statement, known)
            after = self.statement(statement, known)
            if after is None:
                return None
            known = after
        return known


def leaves_early(block, only_break=False):
    """Whether a `break` or `continue` of this loop or switch stands somewhere inside."""
    for s in block.parts[0]:
        if s.kind == 'break' or s.kind == 'continue' and not only_break:
            return True
        if s.kind in ('if', 'block', 'try') and any(leaves_early(b, only_break) for b in s.parts if getattr(b, 'kind', '') == 'block'):
            return True
        if s.kind == 'block' and leaves_early(s, only_break):
            return True
        if s.kind == 'switch' and not only_break and any(leaves_early_by_continue(b) for _, b in s.parts[1]):
            return True
    return False


def leaves_early_by_continue(block):
    return any(s.kind == 'continue' or any(leaves_early_by_continue(b) for b in parts_of(s) if b.kind == 'block') for s in block.parts[0])


def contains_inner_break(body):
    """Whether a case has a `break` that is not the last thing in it."""
    return any(leaves_early(b, True) for s in body.parts[0] if s.kind == 'if' for b in s.parts[1:] if b)


def find_unsure(function):
    """Marks the variables that may be read before they are set, and notes whether the function can come to its end without a `return`."""
    analysis = Assignment()
    known = set(function.arguments)
    function.reaches_end = analysis.block(function.body, known) is not None
    for local in analysis.unsure:
        local.is_unsure = True


def reads(part, local):
    """Whether something does more with a variable than to change it."""
    if local not in used_in(part):
        return False
    if part.kind in ('set', 'change'):
        target = part.parts[-2]
        return reads(part.parts[-1], local) or target.kind != 'local' and reads(target, local)
    return part.kind == 'local' or any(reads(inner, local) for inner in parts_of(part))


def gives_first_value(statement, local):
    """Whether it is `local = …`, with something on the right that does not need the variable itself."""
    if statement.kind != 'set' or statement.parts[0].kind != 'local':
        return False
    return statement.parts[0].parts[0] is local and local not in used_in(statement.parts[1])


class Placing:
    """Finds the places where the variables of a function are declared.

    `at_set` holds the assignments that declare their variable, `before` the variables that are declared before a statement, each with
    whether anything ever reads it from there on."""

    def __init__(self, function):
        self.at_set, self.before, self.at_top = {}, {}, []
        for local in function.locals.values():
            if local.place >= 0 or local not in used_in(function.body):
                continue
            if local.is_unsure:
                self.at_top.append((local, reads(function.body, local)))
                continue
            for kind, statement, is_read in self.in_block(function.body, local, True):
                if kind == 'set':
                    self.at_set[statement] = is_read
                else:
                    self.before.setdefault(statement, []).append((local, is_read))

    def in_block(self, block, local, is_all=False):
        """[('set' or 'before', statement, whether it is read)], or None if it needs a value from outside of the block."""
        users = [s for s in block.parts[0] if local in used_in(s)]
        first = users[0]
        is_read = any(reads(s, local) for s in users)
        if gives_first_value(first, local):
            return [('set', first, is_read)]
        found = []
        for s in users:
            inside = self.in_statement(s, local)
            if inside is None:
                break
            found += inside
        else:
            return found
        if is_all:
            return [('before', first, is_read)]
        analysis = Assignment()
        analysis.block(block, {other for other in used_in(block) if other is not local})
        return None if local in analysis.unsure else [('before', first, is_read)]

    def in_statement(self, s, local):
        kind, parts = s.kind, s.parts
        if kind == 'block':
            return self.in_block(s, local)
        if kind == 'for' and parts[0] and local in used_in(parts[0]):
            first = parts[0].parts[0]
            return [('set', first[0], reads(s, local))] if len(first) == 1 and gives_first_value(first[0], local) else None
        if kind not in ('if', 'while', 'repeat', 'with', 'until', 'for', 'switch', 'try'):
            return None
        blocks = [b for b in parts_of(s) if b.kind == 'block' and local in used_in(b)]
        others = [e for e in parts_of(s) if e.kind != 'block' and local in used_in(e)]
        if others or kind == 'try' and parts[1] is local or kind == 'for' and any(b is parts[2] for b in blocks):
            return None
        found = []
        for block in blocks:
            inside = self.in_block(block, local)
            if inside is None:
                return None
            found += inside
        return found
