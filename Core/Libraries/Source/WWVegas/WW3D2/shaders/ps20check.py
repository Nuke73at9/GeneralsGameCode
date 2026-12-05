"""Tiberium Project: checks shader assembly for what Direct3D 9's ps_2_0 refuses that DXVK lets through.

  python3 -I ps20check.py file.asm ...

ps_2_0 (no ps_2_x caps): a source's swizzle must be .xyzw, a replicate (.x .y .z .w), .yzxw, .zxyw or .wzyx;
texld takes no swizzle or modifier on its coordinate; output registers only by mov; at most 64 arithmetic and
32 texture instructions, 12 temporaries, 32 constants, 8 texture coordinates, 16 samplers; a t register read
must be declared with the components read."""
import re
import sys

ALLOWED = {"xyzw", "xxxx", "yyyy", "zzzz", "wwww", "yzxw", "zxyw", "wzyx"}
COMP = {"r": "x", "g": "y", "b": "z", "a": "w"}


def norm(sw):
    sw = "".join(COMP.get(c, c) for c in sw) or "xyzw"
    return (sw + sw[-1] * 4)[:4]


def check(path):
    bad = []
    arith = tex = 0
    decl = {}
    written = {}
    for n, raw in enumerate(open(path), 1):
        line = raw.split(";")[0].strip()
        if not line or line.startswith("ps_"):
            continue
        op, _, rest = line.partition(" ")
        args = [a.strip() for a in rest.split(",")] if rest.strip() else []
        if op in ("dcl", "dcl_2d"):
            name, _, mask = args[0].partition(".")
            decl[name] = set(norm(mask)[:len(mask)] if mask else "xyzw")
            continue
        if op == "def":
            continue
        base = op[:-4] if op.endswith("_sat") else op
        if base in ("texld", "texkill"):
            tex += 1
        else:
            arith += 1
        # temporaries: every component read must have been written before
        for k, a in enumerate(args[1:], 1):
            name, _, sw = a.lstrip("-").partition(".")
            if not name.startswith("r"):
                continue
            s = norm(sw)
            if base == "texld":
                used = set(s[:2]) if k == 1 else set()	# a 2D sampler's coordinate: its x and y (as fxc writes)
            elif base == "dp3":
                used = set(s[:3])
            elif base == "dp4":
                used = set(s)
            else:
                dm = args[0].partition(".")[2] or "xyzw"
                used = {s[i] for i, c in enumerate("xyzw") if c in dm}
            missing = used - written.get(name, set())
            if missing:
                bad.append(f"{n}: {line}: {name}.{''.join(sorted(missing))} read before it is written")
        if args and args[0].startswith("r"):
            dn, _, dm = args[0].partition(".")
            written.setdefault(dn, set()).update(dm or "xyzw")
        if args and args[0].startswith("o") and base != "mov":
            bad.append(f"{n}: {line}: an output register written by {base}")
        dmask = norm(args[0].partition(".")[2]) if args else "xyzw"
        dcomps = [i for i, c in enumerate("xyzw") if c in (args[0].partition(".")[2] or "xyzw")] if args else [0, 1, 2, 3]
        for k, a in enumerate(args[1:], 1):
            name, _, sw = a.lstrip("-").partition(".")
            s = norm(sw)
            if base == "texld" and k == 1 and (sw or a.startswith("-")):
                bad.append(f"{n}: {line}: texld coordinate with a swizzle or modifier")
            if s not in ALLOWED:
                bad.append(f"{n}: {line}: swizzle .{sw} not in ps_2_0")
            if base in ("rcp", "rsq", "exp", "log", "pow") and s[0] * 4 != s:
                bad.append(f"{n}: {line}: {base} needs a replicate swizzle")
            if name.startswith("t"):
                if base == "texld":
                    used = {"x", "y"}
                elif base == "dp3":
                    used = set(s[:3])
                elif base == "dp4":
                    used = set(s)
                else:
                    used = {s[i] for i in dcomps}
                if name not in decl:
                    bad.append(f"{n}: {line}: {name} not declared")
                elif not used <= decl[name]:
                    bad.append(f"{n}: {line}: {name}.{''.join(sorted(used - decl[name]))} read but not declared")
        for a in args:
            m = re.match(r"-?(r|c|t|s)(\d+)", a)
            if m:
                lim = {"r": 12, "c": 32, "t": 8, "s": 16}[m.group(1)]
                if int(m.group(2)) >= lim:
                    bad.append(f"{n}: {line}: {m.group(0)} beyond ps_2_0's {lim}")
    if arith > 64 or tex > 32:
        bad.append(f"{arith} arithmetic and {tex} texture instructions (ps_2_0: 64 and 32)")
    return bad, arith, tex


ok = True
for p in sys.argv[1:]:
    bad, a, t = check(p)
    print(f"{p}: {a} arithmetic, {t} texture, {'ok' if not bad else str(len(bad)) + ' problems'}")
    for b in bad:
        print("   ", b)
    ok = ok and not bad
sys.exit(0 if ok else 1)
