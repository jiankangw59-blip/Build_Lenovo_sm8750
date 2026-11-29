/* SPDX-License-Identifier: GPL-2.0 */
#ifndef AF_NATIVE_RANK_POLICY_H
#define AF_NATIVE_RANK_POLICY_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
#endif

/* AppOpt's CPU utilisation is expressed in basis points: 10000 = one CPU.
 * The inputs are task-runtime deltas of the same lifetime, not raw TIDs.
 */
#define AF_RANK_PRIME 2U
#define AF_RANK_BROAD 3U
#define AF_RANK_ADAPTIVE 5U
enum af_rank_tier { AF_RANK_ORDINARY, AF_RANK_TOP, AF_RANK_WIDE, AF_RANK_OPEN };

struct af_rank_sample {
	unsigned int tid, usage, score;
	unsigned int explicit_mask;
	bool eligible, was_reserved, reserved;
	enum af_rank_tier prior, tier;
};

struct af_rank_limits {
	unsigned int top, wide, open;
};

struct af_rank_handoff {
	unsigned int pid, hits;
	unsigned long long birth;
};

static inline unsigned int af_rank_min(unsigned int a, unsigned int b)
{
	return a < b ? a : b;
}

static inline unsigned int af_rank_smooth(unsigned int prior, unsigned int usage)
{
	unsigned int weight = usage > prior ? 75 : 15;

	return ((unsigned long long)prior * (100 - weight) +
		(unsigned long long)usage * weight + 50) / 100;
}

static inline bool af_rank_better_process(unsigned int pid, bool game,
					   unsigned int load, unsigned int best_pid,
					   bool best_game, unsigned int best_load)
{
	if (pid <= 1 || load <= 100)
		return false;
	if (best_pid <= 1)
		return true;
	if (game != best_game)
		return game;
	return load != best_load ? load > best_load : pid < best_pid;
}

static inline bool af_rank_ready_handoff(struct af_rank_handoff *h,
					 unsigned int pid,
					 unsigned long long birth,
					 bool game, unsigned int load,
					 unsigned int incumbent,
					 bool incumbent_game,
					 unsigned int incumbent_load)
{
	if (pid <= 1 || pid == incumbent || !birth || !game || load <= 100 ||
	    (incumbent_game &&
	     (2ULL * load < 3ULL * incumbent_load ||
	      load < 1000ULL + incumbent_load))) {
		*h = (struct af_rank_handoff){};
		return false;
	}
	if (!incumbent_game) {
		*h = (struct af_rank_handoff){};
		return true;
	}
	if (h->pid != pid || h->birth != birth)
		*h = (struct af_rank_handoff){ .pid = pid, .birth = birth };
	if (++h->hits < 2)
		return false;
	*h = (struct af_rank_handoff){};
	return true;
}

static inline unsigned int af_rank_median(unsigned int a, unsigned int b,
					  unsigned int c, unsigned int windows)
{
	unsigned int tmp;

	if (!windows)
		return 0;
	if (windows == 1)
		return a;
	if (windows == 2)
		return af_rank_min(a, b);
	if (a > b) {
		tmp = a;
		a = b;
		b = tmp;
	}
	return b > c ? (a > c ? a : c) : b;
}

static inline struct af_rank_limits af_rank_quotas(unsigned int n, bool scaled)
{
	if (!scaled)
		return (struct af_rank_limits){ AF_RANK_PRIME, AF_RANK_BROAD, ~0U };
	/* The original uses ceil(leader threads / divisor), with a cap per tier. */
	return (struct af_rank_limits){
		af_rank_min(n / 4 + !!(n % 4), AF_RANK_PRIME),
		af_rank_min(n / 6 + !!(n % 6), AF_RANK_BROAD),
		af_rank_min(n / 3 + !!(n % 3), AF_RANK_ADAPTIVE),
	};
}

static inline unsigned long long af_rank_preference(const struct af_rank_sample *s,
						      bool incumbent)
{
	/* Compare in fifths of one basis point, retaining the 20% bonus exactly. */
	return 5ULL * s->score +
	       (incumbent ? (s->score > 1500 ? s->score : 1500) : 0);
}

static inline bool af_rank_competes(const struct af_rank_sample *s,
				     enum af_rank_tier tier, bool fresh)
{
	return s->tid > 1 && s->eligible && !s->explicit_mask && s->usage && s->score &&
	       !s->tier && (fresh || s->prior == tier);
}

static inline struct af_rank_limits
af_rank_assign(struct af_rank_sample *tasks, unsigned int count,
	       unsigned int median_count, bool scaled, bool fresh)
{
	struct af_rank_limits slots = af_rank_quotas(median_count, scaled);
	unsigned int i, j, left = 0, reserve = 0, last = 0, gate = 0;
	enum af_rank_tier tier;

	for (i = 0; i < count; i++) {
		struct af_rank_sample *s = &tasks[i];

		s->tier = AF_RANK_ORDINARY;
		s->reserved = s->explicit_mask && !(s->explicit_mask & ~0xc0U) &&
			      (s->usage >= 500 || (s->was_reserved && s->usage > 300));
		reserve += s->reserved;
		left += af_rank_competes(s, AF_RANK_ORDINARY, true);
	}
	slots.top = reserve >= slots.top ? 0 : slots.top - reserve;
	if (scaled) {
		slots.top = af_rank_min(slots.top, left);
		left -= slots.top;
		slots.wide = af_rank_min(slots.wide, left);
		left -= slots.wide;
		slots.open = af_rank_min(slots.open, left);
	}
	for (tier = AF_RANK_TOP; tier <= AF_RANK_WIDE; tier++) {
		unsigned int quota = tier == AF_RANK_TOP ? slots.top : slots.wide;

		for (j = 0; j < quota; j++) {
			unsigned int best = count;
			unsigned long long score = 0;

			for (i = 0; i < count; i++) {
				struct af_rank_sample *s = &tasks[i];
				unsigned long long p;

				if (!af_rank_competes(s, tier, fresh))
					continue;
				p = af_rank_preference(s, s->prior && s->prior <= tier);
				if (p > score ||
				    (p == score && best < count && s->tid < tasks[best].tid)) {
					best = i;
					score = p;
				}
			}
			if (best == count) {
				last = 0;
				break;
			}
			tasks[best].tier = tier;
			last = tasks[best].usage;
		}
	}
	if (last) {
		gate = (unsigned long long)last * 70 / 100;
		if (gate < 500)
			gate = 500;
	}
	/* Fixed quotas bound the candidate loop even with thousands of workers. */
	for (j = 0; j < (scaled ? slots.open : 1); j++) {
		unsigned int best = count;
		unsigned long long score = 0;

		for (i = 0; i < count; i++) {
			struct af_rank_sample *s = &tasks[i];
			unsigned int threshold = s->prior == AF_RANK_OPEN ? 4 * gate / 5 : gate;
			unsigned long long p;

			if (!af_rank_competes(s, AF_RANK_OPEN, fresh) ||
			    (fresh && (!gate || s->usage < threshold)))
				continue;
			if (!scaled) {
				s->tier = AF_RANK_OPEN;
				continue;
			}
			p = af_rank_preference(s, s->prior == AF_RANK_OPEN);
			if (p > score ||
			    (p == score && best < count && s->tid < tasks[best].tid)) {
				best = i;
				score = p;
			}
		}
		if (best == count)
			break;
		tasks[best].tier = AF_RANK_OPEN;
	}
	return slots;
}

static inline unsigned int af_rank_mask(enum af_rank_tier tier, bool warmup,
					bool rankable, unsigned int named)
{
	/* Explicit masks and special DXVK/audio names are applied by the caller. */
	if (named)
		return named;
	if (rankable && (warmup || tier == AF_RANK_OPEN))
		return 0xff;
	if (rankable && tier == AF_RANK_TOP)
		return 0xc0;
	if (rankable && tier == AF_RANK_WIDE)
		return 0xf8;
	return 0x3f;
}
#endif
