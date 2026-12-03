#!/usr/bin/env python3
"""Generate the P6060 keyboard INPUT_PORTS and code table for p6060.cpp (prints C++)."""
BS = chr(92)
QT = chr(39)


def cchar(ch):
    if ch == BS or ch == QT:
        return QT + BS + ch + QT
    return QT + ch + QT


def cstr(s):
    return s.replace(BS, BS + BS).replace('"', BS + '"')


keys = []   # (label, [keycodes], [chars as C expressions], code, shifted code)
for d, s in zip('1234567890-=', '!@#$%^&*()_+'):
    name = {'-': 'MINUS', '=': 'EQUALS'}.get(d, d)
    keys.append(('%s %s' % (d, s), ['KEYCODE_' + name], [cchar(d), cchar(s)], ord(d), ord(s)))
for i in range(26):
    L = chr(65 + i)
    keys.append((L, ['KEYCODE_' + L], [cchar(L.lower()), cchar(L)], 65 + i, 65 + i))
for kc, a, b in [('OPENBRACE', '[', None), ('CLOSEBRACE', ']', None), ('BACKSLASH', BS, None),
                 ('COLON', ';', ':'), ('QUOTE', QT, '"'), ('COMMA', ',', '<'), ('STOP', '.', '>'),
                 ('SLASH', '/', '?'), ('SPACE', ' ', None)]:
    chars = [cchar(a)] + ([cchar(b)] if b else [])
    label = 'Space' if a == ' ' else a + (' ' + b if b else '')
    keys.append((label, ['KEYCODE_' + kc], chars, ord(a), ord(b or a)))
keys += [
    ('END OF LINE', ['KEYCODE_ENTER', 'KEYCODE_ENTER_PAD'], ['13'], 0x8e, 0x8e),
    ('CHAR DELETE', ['KEYCODE_BACKSPACE'], ['8'], 0x82, 0x82),
    ('Cursor Left', ['KEYCODE_LEFT'], ['UCHAR_MAMEKEY(LEFT)'], 0x88, 0x88),
    ('Cursor Right', ['KEYCODE_RIGHT'], ['UCHAR_MAMEKEY(RIGHT)'], 0x8a, 0x8a),
    ('CLEAR', ['KEYCODE_ESC'], ['UCHAR_MAMEKEY(ESC)'], 0x86, 0x86),
]
for i, n in enumerate(['LIST', 'OLD', 'AUTO#', 'SAVE', 'RUN', 'DELETE LINE', 'NEW', 'FETCH']):
    keys.append((n, [], [], 0xf0 + i, 0xf0 + i))
for i in range(16):
    keys.append(('F%d' % (i + 1), ['KEYCODE_F%d' % (i + 1)] if i < 12 else [], [], 0x90 + i, 0x90 + i))

rows = (len(keys) + 15) // 16
out = ['static INPUT_PORTS_START(p6060)']
for i, (label, kcs, chars, code, sc) in enumerate(keys):
    if i % 16 == 0:
        out.append('\tPORT_START("KEY%d")' % (i // 16))
    line = '\tPORT_BIT(0x%04x, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("%s")' % (1 << (i % 16), cstr(label))
    for k in kcs:
        line += ' PORT_CODE(%s)' % k
    for ch in chars:
        line += ' PORT_CHAR(%s)' % ch
    out.append(line)
out.append('\tPORT_START("MOD")')
out.append('\tPORT_BIT(0x0001, IP_ACTIVE_HIGH, IPT_KEYBOARD) PORT_NAME("Shift") PORT_CODE(KEYCODE_LSHIFT) PORT_CODE(KEYCODE_RSHIFT) PORT_CHAR(UCHAR_SHIFT_1)')
out.append('INPUT_PORTS_END')
print('\n'.join(out))
print()
print('// P6060 code of each keyboard bit (KEY0 bit 0 first): unshifted, shifted')
print('static constexpr u8 KEY_CODES[%d][2] = {' % (rows * 16))
for i in range(rows * 16):
    if i < len(keys):
        print('\t{ 0x%02x, 0x%02x },   // %s' % (keys[i][3], keys[i][4], keys[i][0].replace(BS, 'backslash')))
    else:
        print('\t{ 0x00, 0x00 },')
print('};')
print('// KEY_ROWS = %d' % rows)
