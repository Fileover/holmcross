"""eunames.py -- where the names of port/names.txt are in the EU release (reports/eu-port.md).

usage: eunames.py [-o LIST] [-u] [-c]        (after euaddr > build/euaddr.txt; make euaddr does both)
  -o LIST   writes the list: "NAME US EU HOW" per program, names and addresses only
  -u        the names that stay unknown, -c the names whose witnesses contradict each other

euaddr.c lists the witnesses, this weighs them. Of each name, in this order:
  code      relocations in functions that are EU's code exactly, each function one witness, and a function's own code
  pointer   a pointer to it in data whose own place is known, read from EU's file (repeated until nothing new comes)
  near      relocations in the parts of a function that are equal, when the whole is not
  between   the known names before and behind it have moved by the same distance
            (pointers that agree win over this one, and over a function's own code alone: of functions that are the same
            but for what they call, euaddr may have taken the next one)
  bytes     what US has there stands in EU between the known names around it, at one place only (pointers left out)
Nothing of the contents is ever printed.
"""
import bisect
import collections
import glob
import re
import struct
import sys

RAM = range(0x80010000, 0x80200000)


def our_words():
    """every word of our C: a name that is not in it is one of the assembly's"""
    words = set()
    for path in glob.glob("src/*/*.c") + glob.glob("include/*/*.h") + glob.glob("include/*.h"):
        text = re.sub(r"/\*.*?\*/|//[^\n]*|\"(\\.|[^\"\n])*\"|INCLUDE_\w+\([^)]*\)|^\s*extern[^;]*;", " ", open(path).read(),
                      flags=re.S | re.M)
        words.update(re.findall(r"[A-Za-z_]\w*", text))
    return words


def read_names(path="port/names.txt"):
    """module -> {address: (kind, size, [names])}, and module -> the end of its file, and its areas that are no data"""
    mods, end, areas, cur = {}, {}, collections.defaultdict(list), None
    for line in open(path):
        p = line.split()
        if not p or p[0] in ("#", "library", "source", "entry", "clears", "overlays"):
            continue
        if p[0] == "module":
            cur = p[1]
            mods[cur] = {}
        elif cur and p[0] == "end":
            end[cur] = int(p[1], 16)
        elif cur and p[0] in ("code", "jumps", "fixed"):
            areas[cur].append((int(p[1], 16), int(p[2], 16), p[0]))
        elif cur and p[0] in "fvaFVA":
            at, size, name = int(p[1], 16), 0 if len(p) < 4 else int(p[2], 16), p[-1]
            kind = p[0].lower()
            old = mods[cur].get(at)
            if old:
                kind = min(old[0], kind, key="fva".index)
                mods[cur][at] = (kind, max(old[1], size), old[2] + [name])
            else:
                mods[cur][at] = (kind, size, [name])
    return mods, end, areas


def load(module, eu):
    """the bytes of a module's file and the address of the first one"""
    yaml = open(f"config/{module}.yaml").read()
    path = re.search(r"target_path: *(\S+)", yaml).group(1)
    base = int(re.search(r"vram: *(0x[0-9A-Fa-f]+)", yaml).group(1), 16)
    if eu:
        path = path.replace("extracted/", "extracted-eu/").replace("SCUS_946.08", "SCES_003.21")
        path = path.replace("build/blobs/", "build/blobs-eu/")
    data = open(path, "rb").read()
    return (data[2048:] if data[:8] == b"PS-X EXE" else data), base


def word(image, at):
    data, base = image
    return struct.unpack_from("<I", data, at - base)[0] if base <= at <= base + len(data) - 4 else None


class Program:
    def __init__(self, name, names, end, areas):
        self.name, self.names, self.end = name, names, end
        self.areas = areas
        self.us, self.eu = load(name, 0), load(name, 1)
        self.order = sorted(names)
        self.index = {at: i for i, at in enumerate(self.order)}
        self.votes = collections.defaultdict(lambda: collections.defaultdict(lambda: collections.defaultdict(set)))
        self.found = {}                                     # US address -> (EU address, how, number of witnesses)
        self.fights = {}                                    # US address -> {EU address: witnesses}

    def size(self, at):
        """what a name covers: its size, else up to the next name"""
        i = self.index[at]
        room = self.order[i + 1] - at if i < len(self.order) - 1 else 4
        return min(self.names[at][1] or room, room) or room


def settle(p, at, hows):
    """the address most witnesses of these kinds give; a name with two is remembered"""
    count = collections.Counter()
    for how in hows:
        for eu, who in p.votes[at][how].items():
            count[eu] += len(who)
    if not count:
        return False
    if len(count) > 1:
        p.fights.setdefault(at, dict(count))
    (eu, n), = count.most_common(1)
    if len(count) > 1 and count.most_common(2)[1][1] == n:
        return False
    p.found[at] = (eu, hows[-1], n)
    return True


def masked(image, at, size):
    """bytes of the file with every word that looks like an address left out"""
    data, base = image
    b = bytearray(data[at - base:at - base + size])
    for i in range(-at % 4, len(b) - 3, 4):
        if struct.unpack_from("<I", b, i)[0] in RAM:
            b[i:i + 4] = b"PPPP"
    return bytes(b)


def places(image, lo, hi, want, step):
    """where between lo and hi these bytes are, addresses apart; found by their longest piece without one"""
    data, base = image
    piece = max((m for m in re.finditer(rb"(?:(?!PPPP).)+", want, re.S)), key=lambda m: len(m.group().strip(b"\0")))
    hits, i = [], lo - base - 1
    while len(hits) < 2:
        i = data.find(piece.group(), max(i + 1, lo - base + piece.start()), hi - base)
        if i < 0:
            break
        e = base + i - piece.start()
        if e % step == 0 and masked(image, e, len(want)) == want:
            hits.append(e)
    return hits


def main():
    names, ends, areas = read_names()
    progs, pointers, state, funcs = {}, [], {}, []
    ours, library = our_words(), {l.split()[1] for l in open("port/names.txt") if l.startswith("library ")}

    def owner(p, at):
        """the program that has the name; what an overlay only names (kind a) may be main's"""
        if p.name in ("main", "boot", "opening") or at in p.names and (p.names[at][0] != "a" or at not in progs["main"].names):
            return p
        return progs["main"]

    for line in open("build/euaddr.txt"):
        k = line.split()
        if k[0] == "m":
            state[k[1]] = k[2]
            progs[k[1]] = Program(k[1], names[k[1]], ends[k[1]], areas[k[1]])
            continue
        p = progs[k[1]]
        if k[0] == "f":
            funcs.append(k[1:])
            how = "code" if k[8] == "exact" else "near"
            if how == "code" or float(k[7]) >= .7:
                p.votes[int(k[3], 16)][how][int(k[4], 16)].add("itself")
        elif k[0] == "r":
            at, eu = int(k[3], 16), int(k[4], 16)
            own = owner(p, at)
            own.votes[at]["code" if k[5] == "exact" else "near"][eu].add(k[1] + ":" + k[6])
        elif k[0] == "p":
            at = int(k[4], 16)
            own = owner(p, at)
            pointers.append((p, int(k[2], 16), own, at, int(k[5], 16)))

    for p in progs.values():
        if state[p.name] == "same":
            p.found = {at: (at, "same file", 1) for at in p.names}
            continue
        for at in p.names:
            settle(p, at, ["code"])

    def follow_pointers():
        """pointers in data that is known: the EU file says where they lead"""
        new = 0
        for p, place, own, at, plus in pointers:
            i = bisect.bisect_right(p.order, place) - 1
            holder = p.order[i] if i >= 0 else None
            if holder not in p.found or place >= holder + p.size(holder):
                continue
            eu = word(p.eu, place - holder + p.found[holder][0])
            if eu is not None and eu in RAM:
                own.votes[at]["pointer"][eu - plus].add(f"{p.name}@{place:x}")
        for p in progs.values():
            for at in p.names:
                if at not in p.found and settle(p, at, ["pointer"]):
                    new += 1
        return new

    def neighbours():
        new = 0
        for p in progs.values():
            known = [at for at in p.order if at in p.found]
            for a, b in zip(known, known[1:]):
                if p.found[a][0] - a != p.found[b][0] - b:
                    continue
                for at in p.order[p.index[a] + 1:p.index[b]]:
                    p.found[at] = (at + p.found[a][0] - a, "between", 2)
                    new += 1
        return new

    def contents():
        new = 0
        for p in progs.values():
            known = [at for at in p.order if at in p.found]
            ends_eu = p.eu[1] + len(p.eu[0])
            for a, b in zip([p.us[1]] + known, known + [p.end]):
                lo = p.found[a][0] if a in p.found else p.eu[1]
                hi = p.found[b][0] if b in p.found else ends_eu
                for at in p.order[bisect.bisect_right(p.order, a):bisect.bisect_left(p.order, b)]:
                    if at >= p.end:
                        continue
                    want = masked(p.us, at, p.size(at))
                    if len(want.strip(b"\0P")) < 6 or hi > ends_eu:
                        continue
                    hits = places(p.eu, lo, hi, want, 4 if at % 4 == 0 else 1)
                    if len(hits) == 1:
                        p.found[at] = (hits[0], "bytes", 1)
                        new += 1
        return new

    def corrected():
        """names that all their pointers put elsewhere than a guess did; not in a map program that is only linked anew,
        whose code has moved in one piece"""
        new = 0
        for p in progs.values():
            if state[p.name] != "rebuilt":
                continue
            for at, votes in p.votes.items():
                said = votes["pointer"]
                if at not in p.found or len(said) != 1:
                    continue
                (eu, who), = said.items()
                had, how, n = p.found[at]
                alone = how == "code" and n == 1 and votes["code"][had] == {"itself"}
                if had != eu and (alone or how in ("between", "near", "bytes")):
                    p.found[at] = (eu, "pointer", len(who))
                    new += 1
        return new

    while follow_pointers() + neighbours() + corrected():
        pass
    for p in progs.values():
        for at in p.names:
            if at not in p.found:
                settle(p, at, ["near"])
    while follow_pointers() + neighbours() + contents() + corrected():
        pass

    report(progs, state, ours, library)
    if "-c" in sys.argv:
        for p in progs.values():
            for at, votes in sorted(p.fights.items()):
                print("contradiction", p.name, "/".join(p.names[at][2]), f"{at:x}", p.names[at][0],
                      " ".join(f"{e:x}:{n}" for e, n in sorted(votes.items(), key=lambda v: -v[1])))
    if "-u" in sys.argv:
        for p in progs.values():
            for at in p.order:
                if at not in p.found:
                    need = sort_of(p.names[at][0], p.names[at][2], ours, library)
                    print("unknown", p.name, "/".join(p.names[at][2]), f"{at:x}", p.names[at][0], f"{p.size(at):x}", need)
    if "-o" in sys.argv:
        with open(sys.argv[sys.argv.index("-o") + 1], "w") as f:
            write_list(f, progs, state)
    return progs, state, funcs


def sort_of(kind, own, ours, library):
    """what the port wants of it"""
    if kind == "a":
        return "places in our C" if set(own) & ours else "other places"
    if kind == "f":
        return "library functions" if set(own) & library else "game functions"
    return "data in our C" if set(own) & ours else "other data"


def lonely(p, at):
    """whether neither name beside it has moved by the same distance"""
    i, by = p.index[at], p.found[at][0] - at
    return not any(p.found[o][0] - o == by for o in p.order[max(0, i - 1):i + 2] if o != at and o in p.found)


def report(progs, state, ours, library):
    groups = collections.OrderedDict()
    for p in progs.values():
        g = re.sub(r"\d+$", "", p.name) + ("" if state[p.name] == "rebuilt" or not p.name.startswith("cdstg") else
                                           " (relinked)" if state[p.name] == "relinked" else " (same file)")
        for at, (kind, _, own) in p.names.items():
            c = groups.setdefault((g, sort_of(kind, own, ours, library)), collections.Counter())
            eu = p.found.get(at)
            c["all"] += 1
            c["contradicted"] += at in p.fights
            if not eu:
                c["unknown"] += 1
            elif eu[1] in ("code", "pointer", "near"):
                c[eu[1] + (" 2+" if eu[2] > 1 else " 1")] += 1
                c["1 and alone"] += eu[2] == 1 and lonely(p, at)
            else:
                c[eu[1]] += 1
    cols = ["all", "same file", "code 2+", "code 1", "pointer 2+", "pointer 1", "between", "near 2+", "near 1", "bytes", "unknown",
            "contradicted", "1 and alone"]
    print("| program | names | " + " | ".join(cols[1:]) + " |")
    for (g, s), c in sorted(groups.items(), key=lambda x: x[0][1]):
        print(f"| {g} | {s}: {c['all']} | " + " | ".join(str(c[k] or "-") for k in cols[1:]) + " |")


def write_list(f, progs, state):
    f.write("# Where the names of port/names.txt are in the EU release (SCES-00321): names and addresses only.\n"
            "# Made by make euaddr (tools/src/euaddr.c, tools/eunames.py); how sure each one is: reports/eu-port.md.\n"
            "#   module NAME, then NAME US EU HOW. The 108 map programs that are the same file are left out.\n")
    for p in progs.values():
        if state[p.name] == "same":
            continue
        f.write(f"module {p.name}\n")
        for at in p.order:
            if at in p.found and p.names[at][0] != "a":
                eu, how, n = p.found[at]
                f.write(f"{p.names[at][2][0]} {at:x} {eu:x} {how}{n if how in ('code', 'pointer', 'near') else ''}\n")


if __name__ == "__main__":
    main()
