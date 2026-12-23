#!/usr/bin/env python3
"""Compare the translated transitions of the dot display with the original code, run in Unicorn from the same states."""
import argparse
import hashlib
import json
import random
import subprocess
import tempfile
from pathlib import Path

import pefile
from unicorn import UC_ARCH_X86, UC_MODE_32, Uc
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EDI,
                               UC_X86_REG_EDX, UC_X86_REG_ESI, UC_X86_REG_ESP)

ROOT = Path(__file__).resolve().parents[1]
FILES = ROOT / 'build/corpus/win95/_dokumente/Slam_Tilt_Win_RIP_EN/Game Files/SLAMTILT'
SHA = '185d5893c76f025caf5fd08f0aedd35d682123f6ac383b67ba21db0adf14e1c6'
REGISTERS = (UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP, UC_X86_REG_EBP,
             UC_X86_REG_ESI, UC_X86_REG_EDI)
DISPLAY = 0x46bd90          # Two layers of 0xf0 bytes each.
SECOND, MASK = 0x4a0000, 0x4a0800
DAT = 0x1100000


def word(value):
    return list(value.to_bytes(4, 'little'))


def cases(count, seed):
    chance = random.Random(seed)
    noise = lambda n: [chance.choice((0, 255, chance.randrange(256))) for _ in range(n)]
    result = []
    for entry in (0x4075b8, 0x40762c, 0x4076c0):
        for _ in range(count):
            registers = [chance.getrandbits(32) for _ in range(8)]
            registers[0], registers[2], registers[3] = DISPLAY, MASK, SECOND
            result.append({'entry': entry, 'registers': registers,
                           'memory': [[DISPLAY, noise(0x1e0)], [SECOND, noise(0x1e0)], [MASK, noise(0xf0)]]})
    # The options in the display: page, chosen line, shown line and the values.
    for page in (0, 1, 2, 3):
        for line in range(5):
            for shown in {line, chance.randrange(5)}:
                result.append({'entry': 0x407340, 'registers': [chance.getrandbits(32) for _ in range(8)], 'memory': [
                    [0x46c714, word(page)], [0x46c738, word(line)], [0x46c73c, word(shown)], [0x46c730, word(DAT + 0x1000)],
                    [0x46c508, word(chance.randrange(0, 21))], [0x46c50c, word(chance.randrange(0, 21))],
                    [0x46c4fc, word(chance.choice((0x140, 0x320)))], [0x46c500, word(chance.randrange(2))],
                    [0x46c504, word(chance.randrange(2))], [DISPLAY, noise(0x1e0)]]})
    return result


def original(case, code, image, runtime, dat):
    machine = Uc(UC_ARCH_X86, UC_MODE_32)
    for address, data in ((0x400000, image), (0x1000000, runtime), (DAT, dat), (0x2000000, bytes(0x10000)), (0x2100000, b'\xf4')):
        machine.mem_map(address, (len(data) + 0xfff) & ~0xfff)
        machine.mem_write(address, data)
    machine.mem_write(0x401000, code)
    for address, values in case['memory']:
        machine.mem_write(address, bytes(values))
    parts = [(0x400000, len(image)), (0x1000000, len(runtime)), (DAT, len(dat))]
    before = [bytes(machine.mem_read(*part)) for part in parts]
    for register, value in zip(REGISTERS, case['registers']):
        machine.reg_write(register, value)
    machine.reg_write(UC_X86_REG_ESP, 0x200f000)
    machine.mem_write(0x200f000, bytes(word(0x2100000)))
    machine.emu_start(case['entry'], 0x2100000, count=2_000_000)
    changed = []
    for (address, length), old in zip(parts, before):
        now = bytes(machine.mem_read(address, length))
        if now != old:
            changed += [[address + i, now[i]] for i in range(length) if now[i] != old[i]]
    return {'registers': [machine.reg_read(register) for register in REGISTERS],
            'changed': changed}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--count', type=int, default=20)
    args = parser.parse_args()
    raw = (FILES / 'SLAMTILT.EXE').read_bytes()
    assert hashlib.sha256(raw).hexdigest() == SHA, 'Another build of the original program'
    code = pefile.PE(data=raw).get_memory_mapped_image()[0x1000:0x50000]
    state = ROOT / 'build/oracle/demon-full-game'
    dat = FILES / 'DAT/DEMON.DAT'
    wanted = cases(args.count, 1)
    with tempfile.TemporaryDirectory(prefix='slam-transitions-') as name:
        folder = Path(name)
        (folder / 'cases.json').write_text(json.dumps(wanted))
        subprocess.run([args.probe, state, dat, folder / 'cases.json', folder / 'new.json'], check=True)
        new = json.loads((folder / 'new.json').read_text())
    memory = [(state / f'human-{part}.bin').read_bytes() for part in ('image', 'runtime')] + [dat.read_bytes()]
    assert len(new) == len(wanted)
    for number, (case, got) in enumerate(zip(wanted, new)):
        expected = original(case, code, *memory)
        assert got == expected, f'Case {number} ({case["entry"]:x}) differs from the original'
    changed = sum(len(result['changed']) for result in new)
    assert all(result['changed'] for case, result in zip(wanted, new) if case['entry'] != 0x407340)
    print(f'{len(wanted)} transitions equal to the original, {changed} changed bytes')


if __name__ == '__main__':
    main()
