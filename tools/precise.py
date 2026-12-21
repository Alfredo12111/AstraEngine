"""Emit the stable arithmetic variant of an Astra compute module during a GPU build.

Translate the precise qualifier to the result IDs of floating point operations,
including intermediate expression temporaries. Keep the original module intact
for scenes that depend on the original tone and sampling calibration.
"""
import argparse
from pathlib import Path
import struct

# SPIR-V 1.6 core grammar, as in glslang/SPIRV/spirv.hpp.
DECORATE = 71
NO_CONTRACTION = 42
FLOAT_OPS = {
    127, 129, 131, 133, 136, 140, 141,  # FNegate, FAdd, FSub, FMul, FDiv, FRem, FMod
    142, 148,                            # VectorTimesScalar, Dot
}


def decorate(data):
    if len(data) % 4 or len(data) < 20:
        raise ValueError('Invalid module length')
    words = struct.unpack(f'<{len(data)//4}I', data)
    if words[0] != 0x07230203:
        raise ValueError('Missing SPIR-V signature')
    index, start = 5, None
    results, present = [], set()
    while index < len(words):
        size, op = words[index] >> 16, words[index] & 0xffff
        if not size or index+size > len(words):
            raise ValueError(f'Malformed SPIR-V at word {index}')
        if op == DECORATE:
            if start is None:
                start = index
            if words[index+2] == NO_CONTRACTION:
                present.add(words[index+1])
        elif op in FLOAT_OPS:
            results.append(words[index+2])
        index += size
    if start is None or not results:
        raise ValueError('Expected numerical compute shader with descriptor bindings')
    section = b''.join(struct.pack('<III', (3 << 16) | DECORATE, result, NO_CONTRACTION)
                       for result in results if result not in present)
    return data[:start*4] + section + data[start*4:]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('module', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.write_bytes(decorate(args.module.read_bytes()))
