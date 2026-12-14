"""Execute the linked ARM entry stubs with Unicorn; no board/peripheral emulation.

Usage: python check_fault_entry.py path/to/firmware.elf
Requires unicorn and pyelftools in the caller's Python environment.
"""

import struct
import sys

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_MSP, UC_ARM_REG_PSP, UC_ARM_REG_CONTROL, UC_ARM_REG_XPSR,
    UC_ARM_REG_PRIMASK, UC_ARM_REG_BASEPRI, UC_ARM_REG_FAULTMASK,
    UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP,
)


def check(elf):
    symbols = {s.name: s.entry.st_value for s in elf.get_section_by_name('.symtab').iter_symbols()}
    record = elf.get_section_by_name('.fault_record')
    assert record['sh_type'] == 'SHT_NOBITS'
    assert symbols['_ebss'] <= record['sh_addr'] < symbols['_end']
    assert 0x20000000 <= record['sh_addr'] < 0x20020000
    assert symbols['_end'] + 0x2000 <= symbols['_sstack']
    stack_top = symbols['rtos_fault_stack'] + 2048
    handlers = [('HardFault_Handler', 0), ('MemManage_Handler', 1),
                ('BusFault_Handler', 2), ('UsageFault_Handler', 3)]
    cases = [(name, kind, exc, 0, 3 + kind, False)
             for name, kind in handlers
             for exc in (0xFFFFFFF1, 0xFFFFFFFD, 0xFFFFFFED)]
    cases += [('RTOS_FaultPanic', 6, 0, control, 0, False) for control in (0, 2)]
    cases += [('HardFault_Handler', 0, 0xFFFFFFF1, 0, 3, True)]
    for name, kind, exc, control, ipsr, nested in cases:
        uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        uc.mem_map(0x08000000, 0x100000)
        uc.mem_map(0x20000000, 0x20000)
        for section in elf.iter_sections():
            if section['sh_flags'] & 2 and section['sh_type'] != 'SHT_NOBITS':
                uc.mem_write(section['sh_addr'], section.data())
        msp, psp = 0x2001F000, 0x2001E000
        uc.reg_write(UC_ARM_REG_XPSR, 0x01000000 | ipsr)
        uc.reg_write(UC_ARM_REG_CONTROL, control)
        uc.reg_write(UC_ARM_REG_MSP, msp)
        uc.reg_write(UC_ARM_REG_PSP, psp)
        uc.reg_write(UC_ARM_REG_PRIMASK, 0)
        uc.reg_write(UC_ARM_REG_BASEPRI, 0x50)
        uc.reg_write(UC_ARM_REG_FAULTMASK, 0)
        uc.reg_write(UC_ARM_REG_LR, exc)
        uc.reg_write(UC_ARM_REG_R0, kind)
        uc.reg_write(UC_ARM_REG_R1, 0x08001234)
        uc.reg_write(UC_ARM_REG_R2, 73)
        uc.mem_write(msp - 128, bytes([0xA5]) * 128)
        uc.mem_write(psp - 128, bytes([0x5A]) * 128)
        uc.mem_write(symbols['rtos_fault_active'], struct.pack('<I', int(nested)))
        snapshots = []

        def stop_at_dispatch(cpu, address, size, user):
            if address == symbols['rtos_fault_dispatch'] & ~1:
                snapshots.append(struct.unpack('<12I', cpu.mem_read(cpu.reg_read(UC_ARM_REG_R0), 48)))
                cpu.emu_stop()

        uc.hook_add(UC_HOOK_CODE, stop_at_dispatch)
        uc.emu_start(symbols[name] | 1, 0, count=150)
        assert uc.reg_read(UC_ARM_REG_PRIMASK) == 1
        assert uc.mem_read(msp - 128, 128) == bytes([0xA5]) * 128
        assert uc.mem_read(psp - 128, 128) == bytes([0x5A]) * 128
        if nested:
            assert not snapshots
            assert uc.reg_read(UC_ARM_REG_MSP) == msp
        else:
            detail, value = (0x08001234, 73) if name == 'RTOS_FaultPanic' else (0, 0)
            assert snapshots == [(msp, psp, exc, kind, 0, 0x50, 0, control,
                                  ipsr, detail, value, 0)], snapshots
            assert uc.reg_read(UC_ARM_REG_MSP) == stack_top - 48
            assert uc.reg_read(UC_ARM_REG_SP) == stack_top - 48
            assert uc.reg_read(UC_ARM_REG_PSP) == psp
        print(f'PASS {name} exc={exc:08X} control={control} nested={nested}')
    print(f'PASS {len(cases)} ARM entry cases and retained-record linker layout')


if __name__ == '__main__':
    with open(sys.argv[1], 'rb') as source:
        check(ELFFile(source))
