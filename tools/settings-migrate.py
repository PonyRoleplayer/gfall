#!/usr/bin/env python3
"""
tools/settings-migrate.py: turns the game layer's named rule numbers into settings (docs/extending.md, 1).

A rule number is a `#define NAME <number>` in src/game/dagger/play, src/game/dagger/tables or apps/gfall whose name says it is a rule (a chance, a cost, a time, a range...:
one of its words is in RULE below) and not an id, a size, a flag or a place on the screen (NOT_RULE, NOT_FIRST). Each one becomes

    #define NAME GSI(NAME)          in its file, the comment beside it kept (GSF for a float)
    GS_INT(NAME, default, least, most, "A rule number of play/combat/ai.h")     in src/game/dagger/tables/settings.def

so the code that reads NAME is unchanged and reads the setting. The number's type does not change (a plain decimal int stays an int, a float with f stays a float), so
every expression means what it meant; what is lost is that NAME is a constant expression. The script finds where one was needed by compiling: every source of every program
and of the tests is checked with the compiler's syntax pass, and a name that an error or a warning points at (an array's length, a case label, a static initialiser, an #if,
a block-scope array that would become variable-length) is put back as it was. It repeats until nothing is reported.

    python3 tools/settings-migrate.py            # migrate, report
    python3 tools/settings-migrate.py --dry      # list what would be tried, change nothing

Run it in a clean tree, then `make all` and `make hostcheck`: the values are the same, so every test must pass unchanged. Limits are guessed from the name and the value
(guess_limits); look them over in settings.def's diff. Names already in settings.def are left alone, so it can be run again after new rule numbers are named.
"""
import collections
import os
import re
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOTS = ['src/game/dagger/play', 'src/game/dagger/tables', 'apps/gfall']
DEF = 'src/game/dagger/tables/settings.def'
INCLUDE = '#include "game/dagger/tables/settings.h"\n'
# The longest name a setting's row holds (settings.h, SETTING_NAME, less the terminator).
NAME_MOST = 39

DEFINE = re.compile(r'^#define\s+([A-Z][A-Z0-9_]*)\s+\(?(-?\d+|-?\d+\.\d*f|-?\.\d+f)\)?[ \t]*(/\*.*|//.*)?$')
ANY_DEFINE = re.compile(r'^#define\s+([A-Za-z_][A-Za-z0-9_]*)(\([^)]*\))?\s*(.*)$')
# A name is its words between underscores. It is a rule's number when one of its words is in RULE and none is in NOT_RULE, and it does not begin with a word of NOT_FIRST
# (the families of ids: a class, a skill, an item, a castle).
RULE = set("""CHANCE CHANCES PERCENT ODDS ROLL ROLLS MIN MAX MUL MULT DIV DIVISOR BONUS PENALTY COST PRICE VALUE GOLD FEE FINE DAYS HOURS MINUTES SECONDS TICKS MS TIME
DELAY RANGE RADIUS REACH DISTANCE SPEED LEVEL LEVELS DAMAGE HEALTH FATIGUE MAGICKA WEIGHT SCALE FACTOR RATE THRESHOLD PIVOT PER LOSS GAIN ADD EVERY NEAR FAR INNER OUTER
CLIMB WAIT PERIOD REST HEAL REPUTATION LEGAL TRAIN HURT SIGHT ARC TURN NOISE INTERVAL DURATION COOLDOWN STAGGER LIFE SHARE PAY WAGE DEBT LOAN INTEREST
BELOW OVER UNDER WEAR MULTIPLIER FLOOR SPREAD AMOUNT NEUTRAL CHAIN PEOPLE ARMED NUMERATOR POINTS SAFE DIE BARE MINUTE RETIRE AHEAD TIMES CATCH EDGE GATE BRIGHTEST
DARKEST LEAN USES STANDING RANK INVITE OFFER PAUSE HZ DIST FOV PITCH REP IN FADE SINK GRACE RATIO RISE BAND JUMP DROP LAUNCH EXTRA USUAL DAILY WEEKLY""".split())
NOT_RULE = set("""FLAG FLAGS MASK BIT BITS SHIFT ID IDS TAG VERSION SIZE BYTES LEN LENGTH WIRE ROW ROWS OFFSET COUNT KINDS SLOTS MOST CAP INDEX RECORD RECORDS ARCHIVE TEXT
SOUND SND CLIP FRAME FRAMES PIC IMG SCREEN X Y W H COLOR COLOUR KEY SLOT GROUP STRIDE MAGIC HASH FNV BUF LINE NAME PATH SAVE STATE PAGE VIEW PANEL MENU BUTTON ICON FONT
PALETTE TILE PIXEL PIXELS CELL CELLS GRID TABLE FOREVER NONE INVALID UNKNOWN LIMIT GS TEST TRIES STEPS PASSES FIRST LAST BASE KIND TYPE FILE CHUNK BLOCK MODEL MESH
INK RGB ALPHA ANGLE ANSWER MOVIE MACRO OPT PARAM CODE DIR ACTION ACCESS PHASE STAGE DONE USED ALWAYS ANY NEW FULL HALF QUARTER ART FLATS SPRITE MARK HEADER
MARKER SCRIPT OP SLICE COLUMN COLUMNS ROWS LINES CHARS WIDTH HEIGHT TOP LEFT RIGHT BOTTOM MARGIN PAD GAP""".split())
# Names that read as rules and are not: conversions between units, sentinels, columns of a table, a count something is sized by, a constant of nature.
SKIP = set("""PERCENT MAX_RANK ATTRIBUTE_MAX GOLD_MAX STACK_MAX FACTIONS_MAX ANIM_WAIT_HOLD STREET_BACK_FAR IM_NO_GOLD BLESS_LEGAL TURN_UNITS MIX_EFFECTS_MAX DEATH_ROLL_DOWN
CLIMB_MANTLE_SPOTS BODY_PART_ROLLS POISON_DELAY_MIN POISON_DELAY_MAX POISON_DAYS_MIN POISON_DAYS_MAX DISEASE_STAT_HEALTH DISEASE_STAT_FATIGUE DISEASE_STAT_MAGICKA
HOLIDAY_NEW_LIFE ENC_REST_CHOICES ITEMMAKER_SOULS_MAX PRICE_SCALE_ONE FATIGUE_UNIT WEIGHT_UNITS_PER_KG MINUTES_PER_HOUR TICKS_PER_SECOND MS_PER_SECOND
BIOS_TICKS_PER_SECOND NOTICE_MAX HELD_SPELL_LEVEL STEER_WEIGHT_KEYS MOON_PERIOD RAND_MAX_WATCOM ADVANCEMENT_ONE BIOS_HZ JUMP_AVERAGE
PLACE_GRACE_EPOCHS ATTRIBUTE_LEAST BLESS_ATTRIBUTE LYCANTHROPE_ATTRIBUTE ENC_BAND_LOW_HIGH ENC_BAND_WIDE_LOW_HIGH MENS_EXTRA_STYLE WOMENS_EXTRA_STYLE WORD_MAX RATIO_ONE REP_LEAST
MERGED_MAX EXTRA_TABLES UNDER_DEPTH""".split())
NOT_FIRST = set("""CLASS SKILL ATTR ITEM EFFECT CASTLE TEMPLATE REGION FACTION QOP BUILDING KIT MISC CURIO TEXT SND SOUND ENEMY WEAPON ARMOR SPELL QUEST PALACE
BANK BLD CURSE IM HOLIDAY DAY GOD PERSON MOON MASSER SECUNDA ECLIPSE LIST LOGBOOK INVENTORY CHOICE CROSSHAIR CANVAS POPUP HUD LEECH DETERIORATE CLOSE COND
LOCATION DREAM NEWSFLAG GUILD HAUNT NAV ENCHANT ARTIFACT ESPL FACE""".split())


def is_rule(name):
    words = name.split('_')
    return name not in SKIP and words[0] not in NOT_FIRST and any(w in RULE for w in words) and not any(w in NOT_RULE for w in words)


CHANCE = set('CHANCE CHANCES PERCENT ODDS'.split())
DIVIDES = set('DIV DIVISOR SCALE PER EVERY PERIOD UNITS FACTOR RATE SPEED TIME SECONDS MINUTES HOURS DAYS TICKS MS INTERVAL DURATION'.split())
IDENT = re.compile(r'[A-Za-z_][A-Za-z0-9_]*')
DIAG = re.compile(r'^(\S+?):(\d+):(\d+): (?:fatal )?(error|warning): (.*)$')
IN_MACRO = re.compile(r"in expansion of macro '(\w+)'")


def sources(root_list):
    for root in root_list:
        for folder, _, files in os.walk(root):
            for name in sorted(files):
                if name.endswith(('.h', '.c')) and not name.endswith('data.h'):
                    yield os.path.join(folder, name)


def guess_limits(name, text, paired=False):
    """
    least and most as C text: a chance 0..100; a divisor or a time never under 1 (a float: a thousandth); else 0 up to a hundred times the default. A roll's top and a
    lone MAX (one with no NAME_MIN beside it: more likely a table's end than a range's) go no higher than the default: a higher one could run past what the code holds.
    """
    words = set(name.split('_'))
    capped = bool(words & {'ROLL', 'ROLLS'}) or ('MAX' in words and not paired)
    if text.endswith('f'):
        v = float(text[:-1])
        if v > 0:
            return ('0.001f' if DIVIDES & words else '0.0f', '%sf' % repr(float(v if capped else max(v * 100.0, 1.0))))
        if v == 0:
            return ('0.0f', '1000000.0f')
        return ('%sf' % repr(v * 100.0), '0.0f')
    v = int(text)
    if CHANCE & set(name.split('_')) and 0 <= v <= 100:
        return ('0', '100')
    if v > 0:
        return ('1' if DIVIDES & words else '0', str(v if capped else min(max(v * 100, 1000), 1000000000)))
    if v == 0:
        return ('0', '1000000')
    return (str(max(v * 100, -1000000000)), '0')


def compile_jobs():
    """Every program's and the tests' compile commands as one syntax-only command a source file."""
    out = subprocess.run(['make', '-n', '-B', 'build/hostcheck', 'build/gfall-host', 'build/dfrec', 'build/GFALL.EXE', 'build/LEVELFALL.EXE', 'build/DATFALL.EXE',
                          'build/RENDERFALL.EXE', 'build/datfall-host'], capture_output=True, text=True).stdout
    jobs = {}
    for line in out.splitlines():
        if ' -o build/' not in line or '.c' not in line:
            continue
        words = shlex.split(line)
        compiler = words[0]
        flags, files, skip = [], [], False
        for w in words[1:]:
            if skip:
                skip = False
                continue
            if w == '-o':
                skip = True
            elif w.endswith('.c'):
                files.append(w)
            elif w.startswith('-l') or w.startswith('-Wl,') or w in ('-nostdlib', '-mwindows', '-s', '-static', '-no-pie'):
                continue
            else:
                flags.append(w)
        for f in files:
            jobs.setdefault((compiler, tuple(flags), f), None)
    return list(jobs)


def check(jobs):
    """The diagnostics of a syntax pass over every job: (path, line, [macro names of the expansion notes])."""
    env = dict(os.environ, LC_ALL='C')

    def one(job):
        compiler, flags, f = job
        r = subprocess.run([compiler, '-fsyntax-only', '-Wvla', '-fno-diagnostics-show-caret'] + list(flags) + [f], capture_output=True, text=True, env=env)
        return r.stderr

    found = []
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        for text in pool.map(one, jobs):
            current = None
            for line in text.splitlines():
                m = DIAG.match(line)
                if m:
                    current = [m.group(1), int(m.group(2)), [], m.group(5)]
                    found.append(current)
                elif current is not None:
                    current[2].extend(IN_MACRO.findall(line))
    return found


def main():
    dry = '--dry' in sys.argv
    already = set(re.findall(r'^GS_(?:INT|FLOAT)\((\w+),', open(DEF).read(), re.M))
    undefs = set()
    seen = collections.defaultdict(list)
    macros = {}
    for path in list(sources(ROOTS)) + list(sources(['tests', 'src/game/dagger/places', 'src/game/dagger/formats', 'apps'])):
        for number, line in enumerate(open(path, errors='replace').read().split('\n')):
            m = ANY_DEFINE.match(line)
            if m:
                macros.setdefault(m.group(1), set()).update(IDENT.findall(m.group(3)))
            if line.startswith('#undef'):
                undefs.update(IDENT.findall(line[6:]))
    for path in sources(ROOTS):
        for number, line in enumerate(open(path, errors='replace').read().split('\n')):
            m = DEFINE.match(line)
            if m:
                seen[m.group(1)].append((path, number, m.group(2)))
    # A name used inside an index, as a for loop's bound or as a shift's count is a place in a table or a count, whatever it is called: a mod's value could run past what
    # the code holds. Those stay constants (audited 2026-12-08: five of the names first migrated were such, and were put back).
    structural = set()
    for path in list(sources(ROOTS)) + list(sources(['src/game/dagger/places'])):
        text = re.sub(r'/\*.*?\*/', '', open(path, errors='replace').read(), flags=re.S)
        for line in text.split('\n'):
            if line.lstrip().startswith('#define'):
                continue
            for inner in re.findall(r'\[([^\[\]]*)\]', line):
                structural.update(re.findall(r'\b[A-Z][A-Z0-9_]+\b', inner))
            structural.update(re.findall(r'for\s*\([^;]*;[^;]*[<>]=?\s*\(?\s*([A-Z][A-Z0-9_]+)\b', line))
            structural.update(m[1] for m in re.findall(r'(<<|>>)\s*\(?\s*([A-Z][A-Z0-9_]+)\b', line))
    chosen = {}
    for name, places in sorted(seen.items()):
        if len(places) != 1 or name in already or name in undefs or len(name) > NAME_MOST or not is_rule(name) or name in structural:
            continue
        chosen[name] = places[0]
    print('settings-migrate: %d rule numbers to try, %d settings already' % (len(chosen), len(already)))
    if dry:
        for name, (path, number, text) in sorted(chosen.items(), key=lambda kv: kv[1]):
            print('  %s:%d %s %s' % (path, number + 1, name, text))
        return 0

    jobs = compile_jobs()
    before = {(d[0], d[1], d[3]) for d in check(jobs)}
    if before:
        print('settings-migrate: the tree has %d diagnostics of its own before any change; they are left out of the reckoning' % len(before))

    original = {}

    def lines_of(path):
        if path not in original:
            original[path] = open(path, errors='replace').read()
        return open(path, errors='replace').read().split('\n')

    def write(path, lines):
        open(path, 'w').write('\n'.join(lines))

    by_file = collections.defaultdict(list)
    for name, (path, number, text) in chosen.items():
        by_file[path].append((number, name, text))
    for path, items in by_file.items():
        lines = lines_of(path)
        for number, name, text in items:
            m = DEFINE.match(lines[number])
            tail = (' ' + m.group(3)) if m.group(3) else ''
            lines[number] = '#define %s %s(%s)%s' % (name, 'GSF' if text.endswith('f') else 'GSI', name, tail)
        write(path, lines)

    def ensure_include(path):
        text = open(path, errors='replace').read()
        if INCLUDE.strip() in text:
            return
        lines = text.split('\n')
        at = None
        for i, line in enumerate(lines):
            if line.startswith('#include'):
                at = i
                break
        if at is None:
            # A header with no include: after its guard's #define, else at the top.
            at = 0
            for i, line in enumerate(lines[:12]):
                if line.startswith('#define') and i > 0 and lines[i - 1].startswith('#ifndef'):
                    at = i + 1
                    break
        lines.insert(at, INCLUDE.rstrip('\n'))
        write(path, lines)

    for path in by_file:
        ensure_include(path)

    # The settings' lines, a block a file, written before the first check: GSI(NAME) needs its line to be an index at all. A name put back takes its line out again.
    all_settings = set(chosen) | already
    blocks = collections.defaultdict(list)
    for name, (path, number, text) in chosen.items():
        blocks[path].append((number, name, text))
    # A name the code divides by (or takes a remainder by) can never be 0, whatever its name says.
    divided = set()
    for path in sources(ROOTS):
        divided.update(re.findall(r'[/%]\s*\(?\s*\(?(?:float|int|double|df_u32)?\)?\s*([A-Z][A-Z0-9_]*)\b', open(path, errors='replace').read()))
    with open(DEF, 'a') as out:
        for path in sorted(blocks):
            short = path.replace('src/game/dagger/', '')
            out.write('\n/* %s (migrated by tools/settings-migrate.py: the rule each is, and where FALL.EXE has it, is said beside its #define there). */\n' % short)
            for number, name, text in sorted(blocks[path]):
                least, most = guess_limits(name, text, name.endswith('_MAX') and (name[:-4] + '_MIN') in all_settings)
                if name in divided and float(least.rstrip('f')) <= 0:
                    least = '0.001f' if text.endswith('f') else '1'
                # A range's end whose other end is a plain constant (it had to stay one, or was never a rule) cannot cross it.
                other = seen.get(name[:-4] + ('_MAX' if name.endswith('_MIN') else '_MIN')) if name.endswith(('_MIN', '_MAX')) else None
                if other and (name[:-4] + ('_MAX' if name.endswith('_MIN') else '_MIN')) not in all_settings and len(other) == 1:
                    if name.endswith('_MIN'):
                        most = other[0][2]
                    else:
                        least = other[0][2]
                out.write('%s(%s, %s, %s, %s, "A rule number of %s")\n' % ('GS_FLOAT' if text.endswith('f') else 'GS_INT', name, text, least, most, short))

    def restore(name):
        path, number, text = chosen.pop(name)
        lines = open(path, errors='replace').read().split('\n')
        for i, line in enumerate(lines):
            if line.startswith('#define %s %s(%s)' % (name, 'GSF' if text.endswith('f') else 'GSI', name)):
                tail = line[len('#define %s GSI(%s)' % (name, name)):]
                lines[i] = '#define %s %s%s' % (name, text, tail)
                break
        write(path, lines)
        kept = [line for line in open(DEF).read().split('\n') if not re.match(r'GS_(?:INT|FLOAT)\(%s,' % name, line)]
        open(DEF, 'w').write('\n'.join(kept))

    def reaches(identifier, depth=0, visited=None):
        """The migrated names an identifier stands for, through other macros."""
        visited = visited if visited is not None else set()
        if identifier in visited or depth > 6:
            return set()
        visited.add(identifier)
        hit = {identifier} if identifier in chosen else set()
        for inner in macros.get(identifier, ()):
            hit |= reaches(inner, depth + 1, visited)
        return hit

    for round_number in range(1, 40):
        found = [d for d in check(jobs) if (d[0], d[1], d[3]) not in before]
        if not found:
            break
        if '--show' in sys.argv:  # what the compiler said this round, for looking into a run that puts back more than expected
            for d in found[:25]:
                print('  %s:%d: %s %s' % (d[0], d[1], d[3], d[2][:4]))
            kinds = collections.Counter(re.sub(r"'[^']*'", "'..'", d[3]) for d in found)
            print(kinds.most_common(12))
        back = set()
        for path, number, names, message in found:
            try:
                line = open(path, errors='replace').read().split('\n')[number - 1]
            except (OSError, IndexError):
                line = ''
            for identifier in set(IDENT.findall(line)) | set(names) | set(IDENT.findall(message)):
                back |= reaches(identifier)
        if not back:
            print('settings-migrate: %d diagnostics name no migrated number; the first:' % len(found))
            for d in found[:8]:
                print('  %s:%d: %s' % (d[0], d[1], d[3]))
            return 1
        for name in sorted(back):
            restore(name)
        print('settings-migrate: round %d, %d diagnostics, %d names put back, %d left' % (round_number, len(found), len(back), len(chosen)))
    else:
        print('settings-migrate: still not clean after 39 rounds')
        return 1

    blocks = collections.defaultdict(list)
    for name, (path, number, text) in chosen.items():
        blocks[path].append(name)
    print('settings-migrate: %d rule numbers are settings now, in %d files' % (len(chosen), len(blocks)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
