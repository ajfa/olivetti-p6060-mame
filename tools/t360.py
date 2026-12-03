#!/usr/bin/env python3
"""Run 360-semantics tests through the emulated P6060 firmware and compare.
usage: t360.py   (runs MAME in WSL; needs the p6060 build)"""
import subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))

ORG = 0x8000
tests = []      # (name, code lines, ('R', idx, value) or ('C', idx, cc) or ('B', label, hexbytes))
res_n = 0
cc_n = 0


def t(name, code, reg=None, cc=None, mem=None):
    global res_n, cc_n
    lines = list(code)
    checks = []
    if reg is not None:
        r, val = reg
        lines.append('ST %d,RES+%d' % (r, 4 * res_n))
        checks.append(('R', res_n, val if (val is None or isinstance(val, tuple)) else val & 0xffffffff))
        res_n += 1
    if cc is not None:
        k = cc_n
        lines += ['BC 8,C%d0' % k, 'BC 4,C%d1' % k, 'BC 2,C%d2' % k,
                  'LA 5,3(0,0)', 'BC 15,C%ds' % k,
                  'C%d0: LA 5,0(0,0)' % k, 'BC 15,C%ds' % k,
                  'C%d1: LA 5,1(0,0)' % k, 'BC 15,C%ds' % k,
                  'C%d2: LA 5,2(0,0)' % k,
                  'C%ds: STC 5,CCS+%d' % (k, k)]
        checks.append(('C', k, cc))
        cc_n += 1
    if mem is not None:
        checks.append(('B',) + mem)
    tests.append((name, lines, checks))


t('A overflow', ['L 1,K7F', 'A 1,K1'], reg=(1, 0x80000000), cc=3)
t('S negative', ['L 1,K5', 'S 1,K7'], reg=(1, -2), cc=1)
t('AH negative', ['L 1,K10000', 'AH 1,HM8000'], reg=(1, 0x8000), cc=2)
t('LH sign', ['LH 1,HM2'], reg=(1, -2))
t('SH zero', ['L 1,K100', 'SH 1,H100'], reg=(1, 0), cc=0)
t('CR', ['L 1,KM5', 'L 2,K3', 'CR 1,2'], cc=1)
t('CLR', ['L 1,KM5', 'L 2,K3', 'CLR 1,2'], cc=2)
t('LTR', ['L 1,KM5', 'LTR 3,1'], reg=(3, -5), cc=1)
t('LCR', ['L 1,KM5', 'LCR 4,1'], reg=(4, 5), cc=2)
t('LPR', ['L 1,KM5', 'LPR 6,1'], reg=(6, 5), cc=2)
t('LNR', ['L 2,K3', 'LNR 7,2'], reg=(7, -3), cc=1)
t('N zero', ['L 1,KF0', 'N 1,K0F'], reg=(1, 0), cc=0)
t('O', ['L 1,KF0', 'O 1,K0F00'], reg=(1, 0xFFFFF0F0), cc=1)
t('X', ['L 1,KF0', 'X 1,KF0'], reg=(1, 0), cc=0)
t('IC', ['SR 1,1', 'IC 1,BYA5'], reg=(1, 0xA5))
t('ALR carry', ['L 1,KFF', 'L 2,K1', 'ALR 1,2'], reg=(1, 0), cc=2)
t('SLR equal', ['L 1,K1', 'L 2,K1', 'SLR 1,2'], reg=(1, 0), cc=2)
t('SLR borrow', ['L 1,K1', 'L 2,K3', 'SLR 1,2'], reg=(1, -2), cc=1)
t('C', ['L 1,KM1', 'C 1,K1'], cc=1)
t('CL', ['L 1,KM1', 'CL 1,K1'], cc=2)
t('CH', ['L 1,KM1', 'CH 1,HM1'], cc=0)
t('STH', ['L 1,K12345678', 'STH 1,HOUT', 'LH 2,HOUT'], reg=(2, 0x5678))
t('BCT', ['LA 1,5(0,0)', 'SR 2,2', 'B1: LA 2,1(0,2)', 'BCT 1,B1'], reg=(2, 5))
t('MVC overlap', ['MVC BUF+1(7),BUF'], mem=('BUF', '4141414141414141'))
t('CLC low', ['CLC STRA(4),STRB'], cc=1)
t('CLC high', ['CLC STRB(4),STRA'], cc=2)
t('TM ones', ['MVI BYT,X\'C0\'', 'TM BYT,X\'80\''], cc=3)
t('TM zeros', ['MVI BYT,X\'C0\'', 'TM BYT,X\'03\''], cc=0)
t('TM mixed', ['MVI BYT,X\'C0\'', 'TM BYT,X\'81\''], cc=1)
t('NI', ['MVI BYT2,X\'F0\'', 'NI BYT2,X\'3C\''], cc=1, mem=('BYT2', '30'))
t('OI XI', ['MVI BYT3,X\'30\'', 'OI BYT3,X\'0F\'', 'XI BYT3,X\'FF\''], mem=('BYT3', 'c0'))
t('CLI', ['MVI BYT4,X\'80\'', 'CLI BYT4,X\'7F\''], cc=2)
t('AR', ['L 1,K5', 'L 2,KM7', 'AR 1,2'], reg=(1, -2), cc=1)
t('SR', ['L 1,K5', 'L 2,KM7', 'SR 1,2'], reg=(1, 12), cc=2)
t('LA', ['L 1,K5', 'LA 3,100(0,1)'], reg=(3, 105))

t('STM LM', ['L 3,K5', 'L 4,KM7', 'STM 3,4,SAV', 'SR 3,3', 'SR 4,4', 'LM 3,4,SAV', 'AR 3,4'], reg=(3, -2))
t('STM wrap', ['L 14,K1', 'L 15,K3', 'L 0,K5', 'STM 14,0,SAV3', 'L 1,SAV3+8'], reg=(1, 5))
t('BXLE', ['SR 1,1', 'LA 2,1(0,0)', 'LA 3,4(0,0)', 'SR 6,6', 'X1: LA 6,1(0,6)', 'BXLE 1,2,X1'], reg=(6, 5))
t('BXH', ['LA 1,10(0,0)', 'L 2,KM1', 'SR 3,3', 'SR 6,6', 'X2: LA 6,1(0,6)', 'BXH 1,2,X2'], reg=(6, 10))
t('EX', ['LA 1,2(0,0)', 'EX 1,EXMVC', 'BC 15,X3', 'EXMVC: MVC BUF2(1),STRB', 'X3: LA 0,0(0,0)'], mem=('BUF2', '414243ff'))
t('TR', ['TR TRS(4),TRT0'], mem=('TRS', '03020100'))
t('NC', ['NC NCA(2),NCB'], cc=1, mem=('NCA', '0300'))
t('XC', ['XC XCA(2),XCA'], cc=0, mem=('XCA', '0000'))

t('ALM carry', ['MVC M1(4),VFF', 'ALM M1(4),V01(1)'], cc=2, mem=('M1', '00000000'))
t('ALM small', ['MVC M2(2),V00FF', 'ALM M2(2),V01(1)'], cc=1, mem=('M2', '0100'))
t('AM neg', ['MVC M3(4),V5', 'AM M3(4),VFFFE(2)'], cc=2, mem=('M3', '00000003'))
t('AM 1byte', ['MVC M4(2),V0005', 'AM M4(2),VFE(1)'], cc=2, mem=('M4', '0003'))
t('AM ovf', ['MVC M5(2),V7FFF', 'AM M5(2),V01(1)'], cc=3, mem=('M5', '8000'))
t('SM', ['MVC M6(2),V0005', 'SM M6(2),V0007(2)'], cc=1, mem=('M6', 'fffe'))
t('SLM', ['MVC M7(2),V0005', 'SLM M7(2),V07(1)'], cc=1, mem=('M7', 'fffe'))
t('CM', ['CM VFFFF(2),V01(1)'], cc=1)
t('CLM', ['CLM VFFFF(2),V01(1)'], cc=2)
t('CM eq', ['CM V0005(2),V0005(2)'], cc=0)

t('ALRI 0', ['L 9,K5', "DC X'0109'"], reg=(9, None))
t('ALRI 2', ['L 9,K5', "DC X'0129'"], reg=(9, None))
t('SLRI 0', ['L 9,K5', "DC X'0C09'"], reg=(9, None))
t('SRL 0', ['L 9,K100', "DC X'0809'"], reg=(9, 50))
t('SRL 3', ['L 9,K100', "DC X'0839'"], reg=(9, 6))
t('SLL 0', ['L 9,K100', "DC X'0409'"], reg=(9, 200))
t('SLL 3', ['L 9,K100', "DC X'0439'"], reg=(9, 1600))
t('SRA 3', ['L 9,KM100', "DC X'0339'"], reg=(9, -7))
t('SLA 3', ['L 9,KM5', "DC X'0239'"], reg=(9, -80))

t('DIS found', ['LA 0,4(0,0)', 'SR 2,2', 'DIS DTAB(4),DK0A(2)', 'LR 7,1'], reg=(7, ('DTAB', 4)), cc=0)
t('DIS between', ['LA 0,4(0,0)', 'SR 2,2', 'DIS DTAB(4),DK0B(2)', 'LR 7,1'], reg=(7, None), cc=None)
t('DIS low', ['LA 0,4(0,0)', 'SR 2,2', 'DIS DTAB(4),DK01(2)', 'LR 7,1'], reg=(7, None), cc=None)
t('DIS high', ['LA 0,4(0,0)', 'SR 2,2', 'DIS DTAB(4),DK30(2)', 'LR 7,1'], reg=(7, None), cc=None)
t('DIS last', ['LA 0,4(0,0)', 'SR 2,2', 'DIS DTAB(4),DK1E(2)', 'LR 7,1'], reg=(7, ('DTAB', 12)), cc=0)
t('DIS first', ['LA 0,4(0,0)', 'SR 2,2', 'DIS DTAB(4),DK05(2)', 'LR 7,1'], reg=(7, ('DTAB', 0)), cc=0)
t('DIS one', ['LA 0,1(0,0)', 'SR 2,2', 'DIS DTAB(4),DK05(2)', 'LR 7,1'], reg=(7, ('DTAB', 0)), cc=0)
t('DIS off2', ['LA 0,4(0,0)', 'LA 2,2(0,0)', 'DIS DTAB(4),DK33(2)', 'LR 7,1'], reg=(7, ('DTAB', 8)), cc=0)
t('DM', ['L 2,K100', 'L 1,K7', 'DM 1,2,DMOUT'], mem=('DMOUT', '000e0002'))
t('MLH', ['L 1,K7', 'MLH 1,H100'], reg=(1, 700))
t('MLH one', ['L 1,K1', 'MLH 1,H100'], reg=(1, 100))
t('MLH unsigned', ['L 1,K100', 'MLH 1,HM2'], reg=(1, 100 * 0xFFFE))
t('MLH high', ['L 1,K10000', 'MLH 1,H100'], reg=(1, 0x10000 * 100))

for n in (7, 11, 15):
    t('SRL %d' % n, ['L 9,K12345678', "DC X'08%X9'" % n], reg=(9, 0x12345678 >> (n + 1)))
    t('SLL %d' % n, ['L 9,K12345678', "DC X'04%X9'" % n], reg=(9, (0x12345678 << (n + 1)) & 0xffffffff))
    t('SRA %d' % n, ['L 9,KM100', "DC X'03%X9'" % n], reg=(9, -100 >> (n + 1)))
    t('SLA %d' % n, ['L 9,KM5', "DC X'02%X9'" % n], reg=(9, (-5 << (n + 1))))
t('AL carry', ['L 1,K5', 'AL 1,KFF'], reg=(1, 4))
t('AL', ['L 1,K12345678', 'AL 1,K12345678'], reg=(1, 0x2468ACF0))
t('SL', ['L 1,K5', 'SL 1,K7'], reg=(1, -2))
t('SL big', ['L 1,K10000', 'SL 1,K12345678'], reg=(1, 0x10000 - 0x12345678))
t('MLR', ['L 1,K7', 'L 2,K100', 'MLR 1,2'], reg=(1, 700))
t('MLR big', ['L 1,K100', 'L 2,K12345678', 'MLR 1,2'], reg=(1, (100 * 0x12345678) & 0xffffffff))
t('MLR 16x16', ['L 1,K10000', 'L 2,K10000', 'MLR 1,2'], reg=(1, 0))
t('LC', ['LC 1,K5'], reg=(1, -5))
t('LN', ['LN 1,K5'], reg=(1, -5))
t('LN neg', ['LN 1,KM5'], reg=(1, -5))
t('LT', ['LT 1,KM5'], reg=(1, -5), cc=1)
t('MVO', ['MVO MVOA(3),MVOB(2)'], mem=('MVOA', '01234f'))
t('MVN', ['MVN MVNA(4),MVNB'], mem=('MVNA', 'f1f2f3f4'))
t('MVZ', ['MVZ MVZA(4),STRB'], mem=('MVZA', '4a4b4c4d'))

t('CBS 65', ['CBS CBO1(8),CBI1'], mem=('CBO1', '3635'))
t('CBS 65 R0', ['CBS CBO2(8),CBI1'], reg=(0, 2))
t('CBS 7', ['CBS CBO3(8),CBI2'], mem=('CBO3', '37'))
t('CBS 65535', ['CBS CBO4(8),CBI3'], mem=('CBO4', '3635353335'))
t('CBS 1234', ['CBS CBO5(8),CBI4'], mem=('CBO5', '31323334'))
t('CBS 0', ['CBS CBO6(8),CBI5'], mem=('CBO6', '30'))
t('CBS 10', ['CBS CBO7(8),CBI6'], mem=('CBO7', '3130'))
t('CSBH 65', ['CSBH CSO1(1),CSI1(2)'], mem=('CSO1', '0041'))
t('CSBH 1234', ['CSBH CSO2(1),CSI2(5)'], mem=('CSO2', '04d2'))
t('CSBH 7', ['CSBH CSO3(1),CSI3(2)'], mem=('CSO3', '0007'))

t('AM 8 carry', ['MVC Q1(8),Q00FF', 'AM Q1(8),Q0001(8)'], mem=('Q1', '0001000000000000'))
t('AM 6', ['MVC Q2(6),Q123', 'AM Q2(6),Q456(6)'], mem=('Q2', '579be02468ab'))
t('SM 8 borrow', ['MVC Q3(8),Q100', 'SM Q3(8),Q0001(8)'], mem=('Q3', '00ffffffffffffff'))
t('SM 6', ['MVC Q4(6),Q456', 'SM Q4(6),Q123(6)'], mem=('Q4', '333333333333'))
t('SM neg', ['MVC Q5(6),Q123', 'SM Q5(6),Q456(6)'], cc=1, mem=('Q5', 'cccccccccccd'))
t('ALM 8', ['MVC Q6(8),Q00FF', 'ALM Q6(8),Q0001(8)'], mem=('Q6', '0001000000000000'))
t('SLM 8', ['MVC Q7(8),Q100', 'SLM Q7(8),Q0001(8)'], mem=('Q7', '00ffffffffffffff'))
t('CM 8 lt', ['CM Q123(6),Q456(6)'], cc=1)
t('CLM 8 gt', ['CLM Q456(6),Q123(6)'], cc=2)
t('AM 8 by 2', ['MVC Q8(8),Q00FF', 'AM Q8(8),VFFFE(2)'], mem=('Q8', '0000fffffffffffd'))
t('DM 7/2', ['L 2,K7', 'LA 1,2(0,0)', 'DM 1,2,DMO2'], mem=('DMO2', '00030001'))
t('DM 65535/10', ['L 2,KFFFF', 'LA 1,10(0,0)', 'DM 1,2,DMO3'], mem=('DMO3', '19990005'))
t('DM 1/3', ['L 2,K1', 'L 1,K3', 'DM 1,2,DMO4'], mem=('DMO4', '00000001'))
t('EX SRL', ['L 9,K100', 'LA 1,48(0,0)', 'EX 1,EXSRL', 'BC 15,X4', "EXSRL: DC X'0809'", 'X4: LA 0,0(0,0)'], reg=(9, 100 >> 4))

t('LIE found', ['LA 0,6(0,0)', "LIE LSTR,X'44'", 'LR 7,1'], reg=(7, ('LSTR', 3)), cc=0)
t('LIE resid', ['LA 0,6(0,0)', "LIE LSTR,X'44'"], reg=(0, None))
t('LIE none', ['LA 0,6(0,0)', "LIE LSTR,X'5A'", 'LR 7,1'], reg=(7, ('LSTR', 6)), cc=3)
t('LINE found', ['LA 0,4(0,0)', "LINE LSPC,X'20'", 'LR 7,1'], reg=(7, ('LSPC', 3)), cc=0)
t('LINE none', ['LA 0,3(0,0)', "LINE LSPC,X'20'", 'LR 7,1'], reg=(7, ('LSPC', 3)), cc=3)
t('SES found', ['LA 0,4(0,0)', 'SR 2,2', 'SES DTAB(4),DK14(2)', 'LR 7,1'], reg=(7, ('DTAB', 8)), cc=0)
t('SES ord', ['LA 0,4(0,0)', 'SR 2,2', 'SES DTAB(4),DK14(2)'], reg=(2, 2))
t('SES none', ['LA 0,4(0,0)', 'SR 2,2', 'SES DTAB(4),DK0B(2)', 'LR 7,1'], reg=(7, ('DTAB', 16)), cc=None)
t('SESM', ['LA 0,4(0,0)', 'SR 2,2', 'L 1,KFFFF0000', 'SESM DTAB(4),DK140000(4)', 'LR 7,1'], reg=(7, ('DTAB', 8)), cc=0)

src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']
for name, lines, checks in tests:
    src += lines
src += ['DONE: BC 15,DONE', 'ALIGN',
        'K7F: DC X\'7FFFFFFF\'', 'K1: DC F\'1\'', 'K5: DC F\'5\'', 'K7: DC F\'7\'',
        'K10000: DC X\'00010000\'', 'K100: DC F\'100\'', 'KM5: DC F\'-5\'', 'K3: DC F\'3\'',
        'KF0: DC X\'F0F0F0F0\'', 'K0F: DC X\'0F0F0F0F\'', 'K0F00: DC X\'0F0F0000\'',
        'KFF: DC X\'FFFFFFFF\'', 'KM1: DC F\'-1\'', 'K12345678: DC X\'12345678\'',
        'KM7: DC F\'-7\'', "KM100: DC F'-100'",
        'HM8000: DC H\'-32768\'', 'HM2: DC H\'-2\'', 'H100: DC H\'100\'', 'HM1: DC H\'-1\'',
        'HOUT: DC H\'0\'',
        'BYA5: DC X\'A5\'', 'BYT: DC X\'00\'', 'BYT2: DC X\'00\'', 'BYT3: DC X\'00\'',
        'BYT4: DC X\'00\'',
        'BUF: DC X\'4142434445464748\'', 'STRA: DC X\'41424344\'', 'STRB: DC X\'41424345\'',
        "BUF2: DC X'ffffffff'", "TRS: DC X'00010203'", "TRT0: DC X'03020100'",
        "NCA: DC X'0F30'", "NCB: DC X'F30F'", "XCA: DC X'1234'",
        "VFF: DC X'FFFFFFFF'", "V01: DC X'01'", "V00FF: DC X'00FF'", "V5: DC X'00000005'",
        "VFFFE: DC X'FFFE'", "V0005: DC X'0005'", "VFE: DC X'FE'", "V7FFF: DC X'7FFF'",
        "V0007: DC X'0007'", "V07: DC X'07'", "VFFFF: DC X'FFFF'",
        "M1: DS 4", "M2: DS 2", "M3: DS 4", "M4: DS 2", "M5: DS 2", "M6: DS 2", "M7: DS 2",
        'ALIGN', "DTAB: DC X'00050011000a002200140033001e0044'", "DTABA: DC F'0'",
        "DK0A: DC X'000a'", "DK0B: DC X'000b'", "DK01: DC X'0001'", "DK30: DC X'0030'",
        "DK1E: DC X'001e'", "DK05: DC X'0005'", "DK33: DC X'0033'", "DMOUT: DS 4",
        "LSTR: DC X'414243444546'", "LSPC: DC X'20202058'", "DK14: DC X'0014'",
        "DK140000: DC X'00140000'", 'ALIGN', "KFFFF0000: DC X'FFFF0000'",
        "MVOA: DC X'ffffff'", "MVOB: DC X'1234'", "MVNA: DC X'f0f0f0f0'", "MVNB: DC X'01020304'", "MVZA: DC X'0a0b0c0d'",
        'ALIGN', "CBI1: DC X'0041'", "CBI2: DC X'0007'", "CBI3: DC X'ffff'", "CBI4: DC X'04d2'", "CBI5: DC X'0000'", "CBI6: DC X'000a'",
        "CBO1: DS 8", "CBO2: DS 8", "CBO3: DS 8", "CBO4: DS 8", "CBO5: DS 8", "CBO6: DS 8", "CBO7: DS 8",
        "CSI1: DC X'3635'", "CSI2: DC X'313233342c'", "CSI3: DC X'3741'", 'ALIGN', "CSO1: DS 2", "CSO2: DS 2", "CSO3: DS 2",
        'ALIGN', "Q00FF: DC X'0000ffffffffffff'", "Q0001: DC X'0000000000000001'", "Q100: DC X'0100000000000000'",
        "Q123: DC X'123456789abc'", "Q456: DC X'456789abcdef'", "KFFFF: DC X'0000ffff'",
        "Q1: DS 8", "Q2: DS 6", "Q3: DS 8", "Q4: DS 6", "Q5: DS 6", "Q6: DS 8", "Q7: DS 8", "Q8: DS 8",
        "DMO2: DS 4", "DMO3: DS 4", "DMO4: DS 4",
        'ALIGN', 'SAV: DS 8', 'SAV3: DS 12',
        'ALIGN', 'RES: DS %d' % (4 * res_n), 'CCS: DS %d' % max(cc_n, 1)]
code, labels = assemble('\n'.join(src), ORG)
assert len(code) < 0x2000, len(code)
dump_start, dump_len = ORG, len(code)
cmd = ('cd ~/p6060/work && P6060_T360_AT=10 P6060_T360_RUN=1 P6060_T360_ORG=%x P6060_T360_HEX=%s '
       'P6060_T360_DUMP=%x,%x bash $P6060_TOOLS/run.sh 13 -flop1 disks/122.IMD '
       '-debug -debugger none -autoboot_script $P6060_TOOLS/t360.lua >/dev/null; '
       'grep "^REGS\\|^DUMP" mame.out') % (ORG, code.hex(), dump_start, dump_len)
out = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '-e', 'bash', '-lc', cmd], capture_output=True, text=True).stdout
regs = dump = None
for line in out.splitlines():
    if line.startswith('REGS'):
        regs = line.split()[1:]
    if line.startswith('DUMP'):
        dump = bytes.fromhex(line.split()[1])
if dump is None:
    print('no output'); print(out); sys.exit(1)
print('R0-R15', ' '.join(regs))
done = labels['DONE']
print('reached DONE' if regs else '', 'L12 base %04x' % (ORG + 2))
bad = 0
for name, lines, checks in tests:
    for c in checks:
        if c[0] == 'R':
            off = labels['RES'] - ORG + 4 * c[1]
            got = int.from_bytes(dump[off:off + 4], 'big')
            exp = c[2]
            if isinstance(exp, tuple):
                exp = labels[exp[0]] + exp[1]
                c = (c[0], c[1], exp)
            ok = c[2] is None or got == c[2]
            desc = 'reg %08X expected %s' % (got, 'any' if c[2] is None else '%08X' % c[2])
        elif c[0] == 'C':
            off = labels['CCS'] - ORG + c[1]
            got = dump[off]
            ok = got == c[2]
            desc = 'cc %d expected %d' % (got, c[2])
        else:
            off = labels[c[1]] - ORG
            exp = bytes.fromhex(c[2])
            got = dump[off:off + len(exp)]
            ok = got == exp
            desc = 'mem %s expected %s' % (got.hex(), exp.hex())
        if not ok:
            bad += 1
        print('%-4s %-12s %s' % ('ok' if ok else 'FAIL', name, desc))
print('%d failures' % bad)
