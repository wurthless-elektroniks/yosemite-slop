"""Shared loader for macrun suite results: register names, state replay, kick snapshots."""
import gzip, json, struct

NAMES = {
    0x07C: 'HW_DEBUG?', 0x0C0: 'DAC_REGS?', 0x0C4: 'DAC_CNTL?', 0x0A0: 'BUS_CNTL?',
    0x100: 'DST_OFF_PITCH', 0x104: 'DST_X', 0x108: 'DST_Y', 0x10C: 'DST_Y_X', 0x110: 'DST_WIDTH',
    0x114: 'DST_HEIGHT', 0x118: 'DST_HEIGHT_WIDTH', 0x11C: 'DST_X_WIDTH', 0x120: 'DST_BRES_LNTH',
    0x124: 'DST_BRES_ERR', 0x128: 'DST_BRES_INC', 0x12C: 'DST_BRES_DEC', 0x130: 'DST_CNTL',
    0x134: 'DST_Y_X(alt)', 0x138: 'TRAIL_BRES_ERR', 0x13C: 'TRAIL_BRES_INC', 0x140: 'TRAIL_BRES_DEC',
    0x144: 'LEAD_BRES_LNTH', 0x148: 'Z_OFF_PITCH', 0x14C: 'Z_CNTL', 0x150: 'ALPHA_TST_CNTL',
    0x180: 'SRC_OFF_PITCH', 0x184: 'SRC_X', 0x188: 'SRC_Y', 0x18C: 'SRC_Y_X', 0x190: 'SRC_WIDTH1',
    0x194: 'SRC_HEIGHT1', 0x198: 'SRC_HEIGHT1_WIDTH1', 0x19C: 'SRC_X_START', 0x1A0: 'SRC_Y_START',
    0x1A4: 'SRC_Y_X_START', 0x1A8: 'SRC_WIDTH2', 0x1AC: 'SRC_HEIGHT2', 0x1B0: 'SRC_HEIGHT2_WIDTH2',
    0x1B4: 'SRC_CNTL', 0x1C0: 'SCALE_OFF/TEX_0_OFF', 0x1FC: 'SCALE_3D_CNTL',
    0x240: 'HOST_CNTL', 0x280: 'PAT_REG0', 0x284: 'PAT_REG1', 0x288: 'PAT_CNTL',
    0x2A0: 'SC_LEFT', 0x2A4: 'SC_RIGHT', 0x2A8: 'SC_LEFT_RIGHT', 0x2AC: 'SC_TOP', 0x2B0: 'SC_BOTTOM',
    0x2B4: 'SC_TOP_BOTTOM', 0x2C0: 'DP_BKGD_CLR', 0x2C4: 'DP_FRGD_CLR', 0x2C8: 'DP_WRITE_MASK',
    0x2CC: 'DP_CHAIN_MASK', 0x2D0: 'DP_PIX_WIDTH', 0x2D4: 'DP_MIX', 0x2D8: 'DP_SRC',
    0x2E8: 'DST_X_Y', 0x2EC: 'DST_WIDTH_HEIGHT', 0x300: 'CLR_CMP_CLR', 0x304: 'CLR_CMP_MSK',
    0x308: 'CLR_CMP_CNTL', 0x320: 'CONTEXT_MASK', 0x330: 'GUI_TRAJ_CNTL', 0x338: 'GUI_STAT',
    0x33C: 'TEX_PALETTE_INDEX',
    0x340: 'S_X_INC2/STW_EXP', 0x344: 'S_Y_INC2/LOG_MAX_INC', 0x348: 'S_XY_INC2/S_X_INC',
    0x34C: 'S_XINC_START/S_Y_INC', 0x350: 'S_Y_INC/S_START', 0x354: 'S_START/W_X_INC',
    0x358: 'T_X_INC2/W_Y_INC', 0x35C: 'T_Y_INC2/W_START', 0x360: 'T_XY_INC2/T_X_INC',
    0x364: 'T_XINC_START/T_Y_INC', 0x368: 'T_Y_INC/T_START', 0x36C: 'T_START',
    0x370: 'TEX_SIZE_PITCH', 0x374: 'TEX_CNTL', 0x378: 'SECONDARY_TEX_OFF', 0x37C: 'TEX_PALETTE',
    0x3C0: 'RED_X_INC', 0x3C4: 'RED_Y_INC', 0x3C8: 'RED_START', 0x3CC: 'GREEN_X_INC',
    0x3D0: 'GREEN_Y_INC', 0x3D4: 'GREEN_START', 0x3D8: 'BLUE_X_INC', 0x3DC: 'BLUE_Y_INC',
    0x3E0: 'BLUE_START', 0x3E4: 'Z_X_INC', 0x3E8: 'Z_Y_INC', 0x3EC: 'Z_START',
    0x3F0: 'ALPHA_X_INC', 0x3F4: 'ALPHA_Y_INC', 0x3F8: 'ALPHA_START',
    0x700: 'ONE_OVER_AREA_UC', 0x704: 'SETUP_CNTL',
}
for i in range(16):
    NAMES.setdefault(0x200 + 4 * i, 'HOST_DATA%X' % i)
for i in range(1, 11):
    NAMES.setdefault(0x1C0 + 4 * i, 'TEX_%d_OFF' % i)
for v in range(3):
    for j, nm in enumerate(('S', 'T', 'W')):
        NAMES.setdefault(0x6AC + 12 * v + 4 * j, 'V%d_%s' % (v + 1, nm))
for base, nm in ((0x6D0, 'SPEC'), (0x6DC, 'Z'), (0x6E8, 'ARGB'), (0x6F4, 'XY')):
    for v in range(3):
        NAMES.setdefault(base + 4 * v, 'V%d_%s' % (v + 1, nm))

def name(a):
    return NAMES.get(a, '0x%03X' % a)

KICKS_TRI = {0x120, 0x700}
KICKS_2D = {0x118, 0x2EC, 0x11C, 0x114}

def load(fn):
    with gzip.open(fn) as f:
        for l in f:
            yield json.loads(l)

def f32(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xFFFFFFFF))[0]

def replay(rec, kicks=KICKS_TRI | KICKS_2D, state=None):
    """Yield (phase_index, phase, kick_reg, kick_val, state_copy, regs_written_since_last_kick)."""
    st = {} if state is None else state
    for pi, p in enumerate(rec['phases']):
        since = []
        for w in p['writes']:
            a, v = w[0], w[1]
            st[a] = v
            since.append(a)
            if a in kicks:
                yield pi, p, a, v, dict(st), since
                since = []

def chip_label(code):
    return {0x102: '3D RAGE', 0x205: 'RAGE II+DVD', 0x206: 'RAGE IIC', 0x303: 'RAGE LT',
            0x304: 'LT Pro', 0x406: 'Rage Pro', 0x415: 'Rage XL'}.get(code, hex(code))
