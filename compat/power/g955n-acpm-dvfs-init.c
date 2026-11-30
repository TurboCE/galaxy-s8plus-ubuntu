// SPDX-License-Identifier: GPL-2.0-only
/*
 * SM-G955N ACPM DVFS firmware bring-up.
 * Firmware layout and attach protocol follow Samsung's Exynos8895 ACPM
 * framework, Copyright (c) 2015 Samsung Electronics Co., Ltd.
 */
#include <crypto/sha2.h>
#include <linux/bitfield.h>
#include <linux/cpufreq.h>
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>

#define APM_LAYOUT_OFFSET	0x2850
#define APM_SRAM_BYTES		0xb400
#define APM_FRAMEWORK_CHANNEL	4
#define APM_DVFS_CHANNEL	0
#define APM_CPU_BIG		2
#define APM_BIG_START_KHZ	1066000
#define APM_BIG_LOWER_KHZ	962000
#define APM_CPU_LITTLE		3
#define APM_TEST_START_KHZ	1053000
#define APM_TEST_LOWER_KHZ	949000
#define APM_CHANNEL_WORDS	18
#define APM_PLUGIN_WORDS	11
#define APM_INTGR0		0x08
#define APM_INTCR1		0x20
#define APM_SEQ			GENMASK(21, 16)
#define APM_PLUGIN_ID		GENMASK(28, 26)
#define APM_ATTACH		BIT(25)
#define APM_DETACH		BIT(24)
#define APM_DVFS_FILE		"exynos8895_acpm_dvfs.fw"
#define APM_DVFS_OFFSET		0x3800
#define APM_DVFS_BYTES		0x5c00
#define APM_FVMAP_BYTES		0x2000
#define APM_FVMAP_HEADER_BYTES	24
#define APM_FVMAP_RATE_OFFSET	20

#define CPUCL0_CMU_BASE		0x16800000
#define CPUCL1_CMU_BASE		0x16900000
#define CPU_CMU_PLL_CON		0x120
#define CPU_CMU_CPU_MUX		0x1000
#define CPUCL0_CMU_CPU_DIV	0x180c
#define CPUCL1_CMU_CPU_DIV	0x1814
#define CPU_PLL_M		GENMASK(25, 16)
#define CPU_PLL_P		GENMASK(13, 8)
#define CPU_PLL_S		GENMASK(2, 0)
#define CPU_PLL_RUNNING		(BIT(31) | BIT(29))
#define CPU_CLOCK_BUSY		BIT(16)
#define CPU_CLOCK_DIV		GENMASK(11, 0)

/* The four MIF CMUs use the same PLL and DDRPHY2X mux register layout. */
#define MIF_CMU_BASE		0x16000000
#define MIF_CMU_STRIDE		0x100000
#define MIF_PLL_CON		0x100
#define MIF_DDRPHY_MUX		0x1000
#define MIF_BOOT_RATE_KHZ	1794000

static bool activate;
module_param(activate, bool, 0400);
MODULE_PARM_DESC(activate, "Replace the Samsung boot plugin with the checked DVFS firmware");

static bool test_cpu_step;
module_param(test_cpu_step, bool, 0400);
MODULE_PARM_DESC(test_cpu_step, "Test and restore one stock little-cluster step");

static bool register_cpufreq;
module_param(register_cpufreq, bool, 0400);
MODULE_PARM_DESC(register_cpufreq, "Register the CPUFreq trial policy");

static bool allow_dynamic_governors;
module_param(allow_dynamic_governors, bool, 0400);
MODULE_PARM_DESC(allow_dynamic_governors, "Allow automatic CPUFreq governors for the trial policies");

static bool include_big_cluster;
module_param(include_big_cluster, bool, 0400);
MODULE_PARM_DESC(include_big_cluster, "Also register the guarded big-cluster CPUFreq trial policy");

struct acpm_queue {
	u32 id;
	u32 slots;
	void __iomem *tx_front;
	void __iomem *tx_rear;
	void __iomem *tx_base;
	void __iomem *rx_front;
	void __iomem *rx_rear;
	void __iomem *rx_base;
};

static bool apm_range(u32 offset, u32 bytes)
{
	return IS_ALIGNED(offset, 4) && offset <= APM_SRAM_BYTES &&
	       bytes <= APM_SRAM_BYTES - offset;
}

static void __iomem *apm_channel_ptr(void __iomem *sram, void __iomem *channel,
				     unsigned int word, unsigned int bytes)
{
	u32 offset = readl(channel + word * sizeof(u32));

	/* The AP queues are below the shared plugin image and its FVMAP. */
	if (!apm_range(offset, bytes) || offset + bytes > APM_DVFS_OFFSET)
		return NULL;

	return sram + offset;
}

static int apm_prepare_queue(void __iomem *sram, struct acpm_queue *q,
			     u32 id, u32 owner, u32 slots)
{
	void __iomem *h = sram + APM_LAYOUT_OFFSET;
	void __iomem *channel;
	u32 table = readl(h + 8);

	if (readl(h + 24) != 7 || !apm_range(table, 7 * APM_CHANNEL_WORDS * sizeof(u32)))
		return -EINVAL;

	channel = sram + table + id * APM_CHANNEL_WORDS * sizeof(u32);
	if (readl(channel) != id || readl(channel + 8) != owner ||
	    readl(channel + 12) != 1 || readl(channel + 52) != slots ||
	    readl(channel + 56) != 16 ||
	    readl(channel + 68) != 1)
		return -EINVAL;

	q->tx_rear = apm_channel_ptr(sram, channel, 4, 4);
	q->tx_front = apm_channel_ptr(sram, channel, 5, 4);
	q->tx_base = apm_channel_ptr(sram, channel, 6, slots * 16);
	q->rx_rear = apm_channel_ptr(sram, channel, 10, 4);
	q->rx_front = apm_channel_ptr(sram, channel, 11, 4);
	q->rx_base = apm_channel_ptr(sram, channel, 12, slots * 16);
	if (!q->tx_rear || !q->tx_front || !q->tx_base ||
	    !q->rx_rear || !q->rx_front || !q->rx_base)
		return -EINVAL;

	q->id = id;
	q->slots = slots;
	return 0;
}

static int apm_exchange(void __iomem *mailbox, const struct acpm_queue *q,
			u32 msg[4], u32 seq)
{
	u32 tx = readl(q->tx_front), rx = readl(q->rx_rear);
	void __iomem *slot;
	u32 next, front, response;
	unsigned int i;
	int ret;

	if (tx >= q->slots || rx >= q->slots ||
	    tx != readl(q->tx_rear) || rx != readl(q->rx_front))
		return -EBUSY;

	slot = q->tx_base + tx * 16;
	writel(msg[0] | FIELD_PREP(APM_SEQ, seq), slot);
	for (i = 1; i < 4; i++)
		writel(msg[i], slot + i * sizeof(u32));
	writel((tx + 1) % q->slots, q->tx_front);
	writel(BIT(q->id + 16), mailbox + APM_INTGR0);

	ret = readl_poll_timeout(q->rx_front, front, front != rx, 50, 100000);
	if (ret)
		return ret;

	next = (rx + 1) % q->slots;
	slot = q->rx_base + rx * 16;
	response = readl(slot);
	if (front != next || FIELD_GET(APM_SEQ, response) != seq)
		return -EPROTO;

	msg[0] = response;
	for (i = 1; i < 4; i++)
		msg[i] = readl(slot + i * sizeof(u32));
	writel(next, q->rx_rear);
	if (next == readl(q->rx_front))
		writel(BIT(q->id), mailbox + APM_INTCR1);

	return 0;
}

static int apm_set_plugin(void __iomem *mailbox, const struct acpm_queue *q,
			  u32 operation, u32 plugin, u32 seq)
{
	u32 msg[4] = { operation | FIELD_PREP(APM_PLUGIN_ID, plugin) };
	int ret;

	ret = apm_exchange(mailbox, q, msg, seq);
	if (ret)
		return ret;
	if ((msg[0] & (APM_ATTACH | APM_DETACH)) != operation ||
	    FIELD_GET(APM_PLUGIN_ID, msg[0]) != plugin)
		return -EPROTO;
	return 0;
}

/*
 * Samsung's CAL driver measures CPU clocks through the CMU. The firmware
 * FREQ_GET response is not a valid rate on the tested SM-G955N boot.
 */
static int apm_read_cpu_clock(unsigned int domain, u32 *clock)
{
	phys_addr_t base = domain == APM_CPU_BIG ? CPUCL0_CMU_BASE : CPUCL1_CMU_BASE;
	u32 offset = domain == APM_CPU_BIG ? CPUCL0_CMU_CPU_DIV : CPUCL1_CMU_CPU_DIV;
	void __iomem *cmu;
	u32 pll, mux, div, p, rate;
	int ret = -EAGAIN;

	cmu = ioremap(base, offset + sizeof(u32));
	if (!cmu)
		return -ENOMEM;
	mux = readl(cmu + CPU_CMU_CPU_MUX);
	pll = readl(cmu + CPU_CMU_PLL_CON);
	div = readl(cmu + offset);

	/* Only the stable local PLL path is a valid input to this calculation. */
	if (mux != readl(cmu + CPU_CMU_CPU_MUX) ||
	    pll != readl(cmu + CPU_CMU_PLL_CON) || div != readl(cmu + offset) ||
	    mux & (CPU_CLOCK_BUSY | BIT(0)) || div & CPU_CLOCK_BUSY ||
	    (pll & CPU_PLL_RUNNING) != CPU_PLL_RUNNING)
		goto out;

	p = FIELD_GET(CPU_PLL_P, pll);
	if (!p)
		goto out;

	rate = DIV_ROUND_CLOSEST_ULL(26000ULL * FIELD_GET(CPU_PLL_M, pll),
				     (p << FIELD_GET(CPU_PLL_S, pll)) *
				     (FIELD_GET(CPU_CLOCK_DIV, div) + 1));
	if (rate < 100000 || rate > 4000000)
		goto out;

	*clock = rate;
	ret = 0;
out:
	iounmap(cmu);
	return ret;
}

static int apm_check_cpu_boot_rate(struct device *dev, unsigned int domain,
				   u32 expected)
{
	u32 rate;
	int ret;

	ret = apm_read_cpu_clock(domain, &rate);
	if (ret)
		return dev_err_probe(dev, ret, "cannot read CPU domain %u boot clock\n",
				     domain);

	if (rate != expected)
		return dev_err_probe(dev, -EINVAL,
				     "CPU domain %u boot clock %u kHz, expected %u kHz\n",
				     domain, rate, expected);

	return 0;
}

#ifdef CONFIG_CPU_FREQ
static int apm_check_mif_boot_rate(void)
{
	unsigned int channel;

	for (channel = 0; channel < 4; channel++) {
		void __iomem *cmu;
		u32 mux, pll, p, rate = 0;

		cmu = ioremap(MIF_CMU_BASE + channel * MIF_CMU_STRIDE,
			      MIF_DDRPHY_MUX + sizeof(u32));
		if (!cmu)
			return -ENOMEM;

		mux = readl(cmu + MIF_DDRPHY_MUX);
		pll = readl(cmu + MIF_PLL_CON);
		p = FIELD_GET(CPU_PLL_P, pll);
		if (!(mux & (CPU_CLOCK_BUSY | BIT(0))) && p &&
		    (pll & CPU_PLL_RUNNING) == CPU_PLL_RUNNING &&
		    mux == readl(cmu + MIF_DDRPHY_MUX) &&
		    pll == readl(cmu + MIF_PLL_CON))
			rate = DIV_ROUND_CLOSEST_ULL(26000ULL * FIELD_GET(CPU_PLL_M, pll),
						    2 * (p << FIELD_GET(CPU_PLL_S, pll)));
		iounmap(cmu);

		/* The retained 1794 MHz MIF timing covers both big CPU points. */
		if (rate != MIF_BOOT_RATE_KHZ)
			return -EAGAIN;
	}
	return 0;
}

#endif

static int apm_check_firmware(const struct firmware *fw)
{
	static const u8 expected[SHA256_DIGEST_SIZE] = {
		0xa2, 0x72, 0x83, 0x05, 0x13, 0x37, 0x8d, 0xc2,
		0xfc, 0x5b, 0xfa, 0x23, 0xa3, 0xd0, 0x8d, 0xbf,
		0xf3, 0x8f, 0xff, 0xdf, 0x47, 0xb5, 0xb6, 0xc3,
		0xde, 0x57, 0x2c, 0xd4, 0xd0, 0xee, 0xa7, 0xe2,
	};
	u8 sum[SHA256_DIGEST_SIZE];

	if (fw->size != APM_DVFS_BYTES)
		return -EINVAL;
	sha256(fw->data, fw->size, sum);
	if (memcmp(sum, expected, sizeof(sum)))
		return -EBADMSG;
	return 0;
}

static int apm_inspect_cpu_table(void __iomem *map, unsigned int domain,
				 unsigned int *test_levels)
{
	void __iomem *header = map + domain * APM_FVMAP_HEADER_BYTES;
	u8 levels = readb(header + 1);
	u16 offset = readw(header + APM_FVMAP_RATE_OFFSET);
	u32 min = U32_MAX, max = 0, rate, volts;
	u32 upper = domain == APM_CPU_BIG ? APM_BIG_START_KHZ : APM_TEST_START_KHZ;
	u32 lower = domain == APM_CPU_BIG ? APM_BIG_LOWER_KHZ : APM_TEST_LOWER_KHZ;
	unsigned int i;

	if (readb(header) != domain || !levels || levels > 64 ||
	    !IS_ALIGNED(offset, 4) || offset >= APM_FVMAP_BYTES ||
	    levels * 8 > APM_FVMAP_BYTES - offset)
		return -EINVAL;

	for (i = 0; i < levels; i++) {
		rate = readl(map + offset + i * 8);
		volts = readl(map + offset + i * 8 + 4);
		if (rate < 100000 || rate > 4000000 || volts < 300000 || volts > 1600000)
			return -ERANGE;
		min = min_t(u32, min, rate);
		max = max_t(u32, max, rate);
		if (test_levels && rate == upper)
			*test_levels |= BIT(0);
		if (test_levels && rate == lower)
			*test_levels |= BIT(1);
	}

	pr_info("g955n-acpm-dvfs: domain %u has %u firmware levels (%u-%u kHz)\n",
		domain, levels, min, max);
	return 0;
}

static int apm_request_cpu_rate(void __iomem *mailbox, const struct acpm_queue *queue,
				unsigned int domain, u32 target, u32 seq, bool verbose)
{
	/* Samsung ACPM FREQ_REQ is word 2 = 0, with a rate in kHz in word 1. */
	u32 request[4] = { domain, target };
	u32 measured;
	unsigned int attempt;
	int ret;

	ret = apm_exchange(mailbox, queue, request, seq);
	if (ret)
		return ret;

	for (attempt = 0; attempt < 10; attempt++) {
		ret = apm_read_cpu_clock(domain, &measured);
		if (!ret && measured == target) {
			if (verbose)
				pr_info("g955n-acpm-dvfs: domain %u verified at %u kHz\n",
					domain, target);
			return 0;
		}
		usleep_range(1000, 1500);
	}

	return -EIO;
}

static int apm_test_little_step(void __iomem *sram, void __iomem *mailbox,
				u32 rate, unsigned int test_levels)
{
	struct acpm_queue queue;
	int ret, restore;

	/* Both points share the Samsung 676 MHz minimum MIF constraint. */
	if (rate != APM_TEST_START_KHZ || test_levels != (BIT(0) | BIT(1)))
		return -EINVAL;

	ret = apm_prepare_queue(sram, &queue, APM_DVFS_CHANNEL, BIT(4), 7);
	if (ret)
		return ret;

	ret = apm_request_cpu_rate(mailbox, &queue, APM_CPU_LITTLE,
				   APM_TEST_LOWER_KHZ, 3, true);
	restore = apm_request_cpu_rate(mailbox, &queue, APM_CPU_LITTLE,
				       APM_TEST_START_KHZ, 4, true);
	return restore ?: ret;
}

#ifdef CONFIG_CPU_FREQ
static struct cpufreq_frequency_table little_freqs[] = {
	{ .frequency = APM_TEST_LOWER_KHZ },
	{ .frequency = APM_TEST_START_KHZ },
	{ .frequency = CPUFREQ_TABLE_END },
};

static struct cpufreq_frequency_table big_freqs[] = {
	{ .frequency = APM_BIG_LOWER_KHZ },
	{ .frequency = APM_BIG_START_KHZ },
	{ .frequency = CPUFREQ_TABLE_END },
};

static DEFINE_MUTEX(apm_freq_lock);
static cpumask_t little_cpus;
static cpumask_t big_cpus;
static struct {
	void __iomem *sram;
	void __iomem *mailbox;
	struct acpm_queue freq_queue;
	u32 seq;
} apm_cpufreq;

static int g955n_match_cpu_clusters(void)
{
	unsigned int cpu;

	cpumask_clear(&little_cpus);
	cpumask_clear(&big_cpus);

	/* Linux logical CPU numbering follows the boot DT node order. */
	for_each_possible_cpu(cpu) {
		struct device_node *node = of_get_cpu_node(cpu, NULL);

		if (of_device_is_compatible(node, "arm,cortex-a53"))
			cpumask_set_cpu(cpu, &little_cpus);
		else if (of_device_is_compatible(node, "samsung,mongoose-m2"))
			cpumask_set_cpu(cpu, &big_cpus);
		of_node_put(node);
	}

	if (cpumask_weight(&little_cpus) != 4 || cpumask_weight(&big_cpus) != 4)
		return -ENODEV;

	return 0;
}

static unsigned int g955n_cpu_domain(unsigned int cpu)
{
	if (cpumask_test_cpu(cpu, &little_cpus))
		return APM_CPU_LITTLE;
	if (include_big_cluster && cpumask_test_cpu(cpu, &big_cpus))
		return APM_CPU_BIG;
	return 0;
}

static unsigned int g955n_cpufreq_get(unsigned int cpu)
{
	unsigned int domain = g955n_cpu_domain(cpu);
	u32 rate;

	if (!domain || apm_read_cpu_clock(domain, &rate))
		return 0;
	return rate;
}

static int g955n_cpufreq_init(struct cpufreq_policy *policy)
{
	unsigned int domain = g955n_cpu_domain(policy->cpu);
	unsigned int rate = g955n_cpufreq_get(policy->cpu);
	struct cpufreq_frequency_table *table;

	if (!rate)
		return -ENODEV;

	if (domain == APM_CPU_BIG) {
		cpumask_copy(policy->cpus, &big_cpus);
		table = big_freqs;
	} else {
		cpumask_copy(policy->cpus, &little_cpus);
		table = little_freqs;
	}

	if (rate != table[0].frequency && rate != table[1].frequency)
		return -ENODEV;

	policy->shared_type = CPUFREQ_SHARED_TYPE_ALL;
	policy->cur = rate;
	policy->freq_table = table;
	policy->cpuinfo.transition_latency = 15 * NSEC_PER_MSEC;
	policy->suspend_freq = table[1].frequency;
	return 0;
}

static int g955n_cpufreq_target(struct cpufreq_policy *policy, unsigned int index)
{
	struct cpufreq_frequency_table *table = policy->freq_table;
	unsigned int domain = g955n_cpu_domain(policy->cpu);
	u32 previous, rate;
	int ret = 0, restore;

	if (index >= 2)
		return -EINVAL;

	mutex_lock(&apm_freq_lock);
	previous = g955n_cpufreq_get(policy->cpu);
	if (previous != table[0].frequency && previous != table[1].frequency) {
		ret = -EAGAIN;
		goto unlock;
	}

	rate = table[index].frequency;
	if (rate == previous)
		goto unlock;

	if (domain == APM_CPU_BIG) {
		ret = apm_check_mif_boot_rate();
		if (ret)
			goto unlock;
	}

	apm_cpufreq.seq = apm_cpufreq.seq % FIELD_MAX(APM_SEQ) + 1;
	ret = apm_request_cpu_rate(apm_cpufreq.mailbox, &apm_cpufreq.freq_queue,
				  domain, rate, apm_cpufreq.seq, false);
	if (ret && g955n_cpufreq_get(policy->cpu) != previous) {
		apm_cpufreq.seq = apm_cpufreq.seq % FIELD_MAX(APM_SEQ) + 1;
		restore = apm_request_cpu_rate(apm_cpufreq.mailbox, &apm_cpufreq.freq_queue,
					      domain, previous, apm_cpufreq.seq, false);
		if (restore)
			pr_err("g955n-acpm-dvfs: domain %u cannot restore %u kHz: %d\n",
			       domain, previous, restore);
	}
unlock:
	mutex_unlock(&apm_freq_lock);
	return ret;
}

static struct cpufreq_driver g955n_cpufreq_driver = {
	.name = "g955n-acpm",
	.flags = CPUFREQ_IS_COOLING_DEV,
	.init = g955n_cpufreq_init,
	.verify = cpufreq_generic_frequency_table_verify,
	.get = g955n_cpufreq_get,
	.suspend = cpufreq_generic_suspend,
	.target_index = g955n_cpufreq_target,
};

static int apm_register_policies(void __iomem *sram, void __iomem *mailbox,
				 u32 rate, unsigned int test_levels, unsigned int big_levels)
{
	int ret;

	if (rate != APM_TEST_START_KHZ || test_levels != (BIT(0) | BIT(1)))
		return -EINVAL;

	if (include_big_cluster) {
		if (big_levels != (BIT(0) | BIT(1)))
			return -EINVAL;
		ret = apm_check_mif_boot_rate();
		if (ret)
			return ret;
	}

	ret = apm_prepare_queue(sram, &apm_cpufreq.freq_queue,
				APM_DVFS_CHANNEL, BIT(4), 7);
	if (ret)
		return ret;

	apm_cpufreq.sram = sram;
	apm_cpufreq.mailbox = mailbox;
	apm_cpufreq.seq = 3;
	if (!allow_dynamic_governors)
		g955n_cpufreq_driver.flags |= CPUFREQ_NO_AUTO_DYNAMIC_SWITCHING;
	ret = cpufreq_register_driver(&g955n_cpufreq_driver);
	if (ret) {
		apm_cpufreq.sram = NULL;
		apm_cpufreq.mailbox = NULL;
	}
	return ret;
}
#endif

static int apm_dvfs_init(struct device *dev, void __iomem *sram,
			 void __iomem *mailbox, const struct firmware *fw)
{
	void __iomem *h = sram + APM_LAYOUT_OFFSET;
	void __iomem *boot, *dvfs;
	u32 table = readl(h), state, rate;
	unsigned int test_levels = 0, big_levels = 0;
	struct acpm_queue framework;
	int ret;

	if (readl(h + 4) != 6 || !apm_range(table, 6 * APM_PLUGIN_WORDS * sizeof(u32)) ||
	    table + 6 * APM_PLUGIN_WORDS * sizeof(u32) > APM_DVFS_OFFSET)
		return -EINVAL;

	boot = sram + table + 2 * APM_PLUGIN_WORDS * sizeof(u32);
	dvfs = boot + APM_PLUGIN_WORDS * sizeof(u32);
	if (readl(boot) != 2 || readl(dvfs) != 3 ||
	    readl(boot + 4) != (APM_DVFS_OFFSET | 1) ||
	    readl(dvfs + 4) != (APM_DVFS_OFFSET | 1) ||
	    readl(boot + 32) != APM_DVFS_BYTES || readl(dvfs + 32) != APM_DVFS_BYTES ||
	    readb(boot + 36) || readb(dvfs + 36) != 1)
		return -EINVAL;

	ret = apm_prepare_queue(sram, &framework, APM_FRAMEWORK_CHANNEL, BIT(0), 3);
	if (ret)
		return ret;

	/* Refuse unsupported CPU states before replacing the boot plug-in. */
	if (register_cpufreq || test_cpu_step) {
		ret = apm_check_cpu_boot_rate(dev, APM_CPU_LITTLE,
					      APM_TEST_START_KHZ);
		if (ret)
			return ret;
	}
	if (include_big_cluster) {
		ret = apm_check_cpu_boot_rate(dev, APM_CPU_BIG,
					      APM_BIG_START_KHZ);
		if (ret)
			return ret;
	}

	if (readb(dvfs + 28) == 1 && !readb(boot + 28))
		goto read_map;

	if (readb(boot + 28) != 1 || readb(dvfs + 28))
		return -EBUSY;

	dev_info(dev, "ACPM DVFS firmware and framework channel preflight passed\n");
	if (!activate)
		return 0;

	ret = apm_set_plugin(mailbox, &framework, APM_DETACH, 2, 1);
	if (!ret)
		ret = readb_poll_timeout(boot + 28, state, !state, 50, 100000);
	if (ret)
		return dev_err_probe(dev, ret, "ACPM boot plugin detach failed\n");

	memcpy_toio(sram + APM_DVFS_OFFSET, fw->data, fw->size);
	ret = apm_set_plugin(mailbox, &framework, APM_ATTACH, 3, 2);
	if (!ret)
		ret = readb_poll_timeout(dvfs + 28, state, state == 1, 50, 100000);
	if (ret)
		return dev_err_probe(dev, ret, "ACPM DVFS plugin attach failed\n");

read_map:
	ret = apm_inspect_cpu_table(sram + APM_DVFS_OFFSET + APM_DVFS_BYTES,
				    APM_CPU_BIG, &big_levels);
	if (!ret)
		ret = apm_inspect_cpu_table(sram + APM_DVFS_OFFSET + APM_DVFS_BYTES,
					    APM_CPU_LITTLE, &test_levels);
	if (ret || !activate)
		return ret;

	ret = apm_read_cpu_clock(APM_CPU_BIG, &rate);
	if (ret)
		return ret;
	pr_info("g955n-acpm-dvfs: domain 2 CMU CPU frequency %u kHz\n", rate);
	if (include_big_cluster && rate != APM_BIG_START_KHZ)
		return -EINVAL;
	ret = apm_read_cpu_clock(APM_CPU_LITTLE, &rate);
	if (ret)
		return ret;
	pr_info("g955n-acpm-dvfs: domain 3 CMU CPU frequency %u kHz\n", rate);
	if (test_cpu_step)
		ret = apm_test_little_step(sram, mailbox, rate, test_levels);
#ifdef CONFIG_CPU_FREQ
	if (register_cpufreq)
		ret = apm_register_policies(sram, mailbox, rate, test_levels, big_levels);
#endif
	return ret;
}

static int __init g955n_acpm_dvfs_probe(void)
{
	void __iomem *sram, *mailbox;
	const struct firmware *fw;
	struct platform_device *pdev;
	struct device_node *node;
	struct resource mem, regs;
	int ret;

	if ((test_cpu_step || register_cpufreq) && !activate)
		return -EINVAL;
	if ((include_big_cluster || allow_dynamic_governors) && !register_cpufreq)
		return -EINVAL;
	if (register_cpufreq && test_cpu_step)
		return -EINVAL;
	if (register_cpufreq && !IS_ENABLED(CONFIG_CPU_FREQ))
		return -EOPNOTSUPP;
	if (!of_machine_is_compatible("samsung,dream2lteks"))
		return -ENODEV;

	node = of_find_compatible_node(NULL, NULL, "samsung,exynos8895-acpm-layout");
	if (!node)
		return -ENODEV;

	ret = of_address_to_resource(node, 0, &mem);
	if (!ret)
		ret = of_address_to_resource(node, 1, &regs);
	pdev = ret ? NULL : of_find_device_by_node(node);
	of_node_put(node);
	if (ret)
		return ret;
	if (!pdev)
		return -ENODEV;

	if (mem.start != 0x16500000 || resource_size(&mem) != APM_SRAM_BYTES ||
	    regs.start != 0x16440000 || resource_size(&regs) != 0x1000) {
		ret = -EINVAL;
		goto put;
	}

#ifdef CONFIG_CPU_FREQ
	if (register_cpufreq) {
		ret = g955n_match_cpu_clusters();
		if (ret)
			goto put;
	}
	if (include_big_cluster) {
		ret = apm_check_mif_boot_rate();
		if (ret)
			goto put;
	}
#endif

	ret = request_firmware_direct(&fw, APM_DVFS_FILE, &pdev->dev);
	if (ret)
		goto put;
	ret = apm_check_firmware(fw);
	if (ret)
		goto release;

	sram = ioremap(mem.start, resource_size(&mem));
	mailbox = ioremap(regs.start, resource_size(&regs));
	ret = sram && mailbox ? apm_dvfs_init(&pdev->dev, sram, mailbox, fw) : -ENOMEM;
	if (!register_cpufreq || ret) {
		if (mailbox)
			iounmap(mailbox);
		if (sram)
			iounmap(sram);
	}
release:
	release_firmware(fw);
put:
	put_device(&pdev->dev);
	/* The one-shot diagnostic does not leave an inert module loaded. */
	return register_cpufreq ? ret : ret ?: -ECANCELED;
}

static void __exit g955n_acpm_dvfs_exit(void)
{
#ifdef CONFIG_CPU_FREQ
	if (apm_cpufreq.mailbox) {
		cpufreq_unregister_driver(&g955n_cpufreq_driver);
		iounmap(apm_cpufreq.mailbox);
		iounmap(apm_cpufreq.sram);
	}
#endif
}

module_init(g955n_acpm_dvfs_probe);
module_exit(g955n_acpm_dvfs_exit);
MODULE_FIRMWARE(APM_DVFS_FILE);
MODULE_DESCRIPTION("SM-G955N opt-in ACPM DVFS firmware and table qualification");
MODULE_LICENSE("GPL");
