/* SPDX-License-Identifier: GPL-2.0 */
#include <assert.h>
#include <stdio.h>
#include "native_rank_policy.h"

#define SAMPLE(id, load) { .tid = id, .usage = load, .score = load, .eligible = true }

int main(void)
{
	struct af_rank_sample regular[] = {
		SAMPLE(100, 4800), SAMPLE(101, 3900), SAMPLE(102, 1800),
		SAMPLE(103, 1450), SAMPLE(104, 1100), SAMPLE(105, 850),
		SAMPLE(106, 760), SAMPLE(107, 300),
	};
	struct af_rank_sample reserved[] = {
		{ .tid = 20, .usage = 3000, .score = 3000, .explicit_mask = 0xc0 },
		{ .tid = 30, .usage = 2900, .score = 2900, .explicit_mask = 0xf0 },
		{ .tid = 99, .usage = 500, .score = 500, .eligible = true, .prior = AF_RANK_TOP },
		SAMPLE(4, 700), SAMPLE(5, 700), SAMPLE(3, 700), SAMPLE(6, 400),
	};
	struct af_rank_handoff h = {};
	struct af_rank_limits q;

	assert(!af_rank_better_process(14, true, 100, 20, false, 5000));
	assert(af_rank_better_process(14, true, 101, 20, false, 5000));
	assert(!af_rank_better_process(14, false, 5000, 20, true, 101));
	assert(af_rank_better_process(14, true, 5000, 20, true, 5000));
	assert(af_rank_ready_handoff(&h, 14, 2, true, 101, 20, false, 5000));
	assert(!af_rank_ready_handoff(&h, 14, 2, true, 4499, 20, true, 3000));
	assert(!af_rank_ready_handoff(&h, 14, 2, true, 4500, 20, true, 3000));
	assert(!af_rank_ready_handoff(&h, 14, 3, true, 4500, 20, true, 3000));
	assert(af_rank_ready_handoff(&h, 14, 3, true, 4500, 20, true, 3000));
	assert(af_rank_smooth(500, 900) == 800 && af_rank_smooth(900, 500) == 840);
	assert(af_rank_median(8, 3, 0, 2) == 3);
	assert(af_rank_median(8, 3, 11, 3) == 8);
	q = af_rank_quotas(40, true);
	assert(q.top == 2 && q.wide == 3 && q.open == 5);
	q = af_rank_quotas(2, true);
	assert(q.top == 1 && q.wide == 1 && q.open == 1);

	q = af_rank_assign(regular, 8, 40, true, true);
	assert(q.top == 2 && q.wide == 3 && q.open == 3);
	assert(regular[0].tier == AF_RANK_TOP && regular[1].tier == AF_RANK_TOP);
	assert(regular[2].tier == AF_RANK_WIDE && regular[4].tier == AF_RANK_WIDE);
	assert(regular[5].tier == AF_RANK_OPEN && regular[6].tier == AF_RANK_ORDINARY);
	regular[6].prior = AF_RANK_OPEN;
	af_rank_assign(regular, 8, 40, true, true);
	assert(regular[6].tier == AF_RANK_OPEN);

	q = af_rank_assign(reserved, 7, 40, false, true);
	assert(q.top == 1 && reserved[0].reserved && !reserved[1].reserved);
	assert(reserved[2].tier == AF_RANK_TOP && reserved[0].tier == AF_RANK_ORDINARY);
	reserved[2].prior = AF_RANK_ORDINARY;
	reserved[5].prior = AF_RANK_TOP;
	af_rank_assign(reserved, 7, 40, false, false);
	assert(reserved[2].tier == AF_RANK_ORDINARY && reserved[5].tier == AF_RANK_TOP);

	assert(af_rank_mask(AF_RANK_TOP, false, true, 0) == 0xc0);
	assert(af_rank_mask(AF_RANK_WIDE, false, true, 0) == 0xf8);
	assert(af_rank_mask(AF_RANK_OPEN, false, true, 0) == 0xff);
	assert(af_rank_mask(AF_RANK_TOP, true, true, 0) == 0xff);
	assert(af_rank_mask(AF_RANK_TOP, true, true, 0xf0) == 0xf0);
	assert(af_rank_mask(AF_RANK_TOP, true, false, 0xfc) == 0xfc);
	assert(af_rank_mask(AF_RANK_ORDINARY, true, false, 0) == 0x3f);
	puts("AppOpt native rank: load, handoff, quotas, reservation and mask policy passed");
	return 0;
}
