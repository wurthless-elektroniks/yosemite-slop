/*
 * AltiVec encodings that no instruction uses, to see what a real decoder does
 * with them: an illegal instruction trap, or something else.
 *
 * Opt-in (-m altivec-rsv), because the architecture promises nothing here.
 */
#include <stdio.h>
#include <string.h>
#include "ppcref.h"

/* Extended opcodes (bits 21-31) of the VX and VXR instructions. */
static const uint16_t vx[] =
{
	0, 2, 4, 6, 8, 10, 12, 14, 64, 66, 68, 70, 72, 74, 76, 78,
	128, 130, 132, 134, 140, 142, 198, 206, 258, 260, 264, 266, 268, 270,
	322, 324, 328, 330, 332, 334, 384, 386, 388, 394, 396, 398, 452, 454, 458, 462,
	512, 514, 516, 518, 520, 522, 524, 526, 576, 578, 580, 582, 584, 586, 588, 590,
	640, 642, 644, 646, 650, 652, 654, 708, 710, 714, 718,
	768, 770, 772, 774, 776, 778, 780, 782, 832, 834, 836, 838, 840, 842, 844, 846,
	896, 898, 900, 902, 906, 908, 966, 970, 974,
	1024, 1026, 1028, 1034, 1036, 1088, 1090, 1092, 1098, 1100, 1152, 1154, 1156,
	1220, 1282, 1284, 1346, 1408, 1410, 1536, 1540, 1544, 1600, 1604, 1608,
	1664, 1672, 1792, 1800, 1856, 1920, 1928,
	/* compares with Rc = 1 */
	1030, 1094, 1158, 1222, 1478, 1542, 1606, 1670, 1734, 1798, 1862, 1926, 1990
};

static int is_defined(int xo)
{
	int i, low = xo & 63;

	if (low >= 32 && low <= 47)
		return low != 35 && low != 45 && !(low == 44 && (xo & 0x400));
	for (i = 0; i < (int)(sizeof(vx) / sizeof(vx[0])); i++)
		if (vx[i] == xo)
			return 1;
	return 0;
}

static void generate(pr_gen *g)
{
	char name[PR_NAME_LEN];
	int xo, n;

	for (xo = 0; xo < 2048; xo++)
	{
		if (is_defined(xo))
			continue;
		sprintf(name, "op4_%04d", xo);
		if (!pr_begin(g, name, "", (4u << 26) | (3u << 21) | (4u << 16) | (5u << 11) | (uint32_t)xo, PR_G_RESERVED))
			continue;
		pr_in(g, PR_VR, 3);
		pr_in(g, PR_VR, 4);
		pr_in(g, PR_VR, 5);
		pr_in(g, PR_VSCR, 0);
		pr_in(g, PR_CR, 0);
		pr_out(g, PR_VR, 3);
		pr_out(g, PR_VSCR, 0);
		pr_out(g, PR_CR, 0);
		for (n = 0; n < 2; n++)
		{
			pr_rand_bytes(g, g->st.vr[3], 16);
			pr_rand_bytes(g, g->st.vr[4], 16);
			pr_rand_bytes(g, g->st.vr[5], 16);
			g->st.cr = pr_rand(g);
			g->st.vscr = PR_VSCR_NJ;
			pr_case(g);
		}
		pr_end(g);
	}
}

const pr_module pr_mod_altivec_rsv =
{
	"altivec-rsv", "reserved AltiVec encodings", PR_CAP_ALTIVEC, 1, generate
};
