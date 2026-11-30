// SPDX-License-Identifier: GPL-2.0-only
/*
 * Bounded Exynos8895 CSIS1 receiver and opt-in VC0 DMA tests.
 * Register offsets, D-PHY settings and mode from Samsung FIMC-IS sources.
 */
#include <dt-bindings/clock/samsung,exynos8895.h>
#include <linux/atomic.h>
#include <linux/bitfield.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/highmem.h>
#include <linux/iommu.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/ioport.h>
#include <linux/mfd/syscon.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/property.h>
#include <linux/regmap.h>
#include <linux/scatterlist.h>
#include <linux/sizes.h>
#include <linux/vmalloc.h>

#if !defined(G955N_CSIS_LINK_ONLY) && IS_ENABLED(CONFIG_MEDIA_CONTROLLER) && \
	IS_REACHABLE(CONFIG_VIDEO_DEV) && \
	IS_REACHABLE(CONFIG_V4L2_FWNODE)
#define G955N_CSIS1_MEDIA
#include <linux/uaccess.h>
#include <media/media-device.h>
#include <media/v4l2-async.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fh.h>
#include <media/v4l2-ioctl.h>
#include <media/v4l2-subdev.h>
#if IS_REACHABLE(CONFIG_VIDEOBUF2_VMALLOC) && IS_REACHABLE(CONFIG_VIDEOBUF2_V4L2)
#define G955N_CSIS1_STREAMING
#include <linux/workqueue.h>
#include <media/videobuf2-v4l2.h>
#include <media/videobuf2-vmalloc.h>
#endif
#endif

#define CAM_CMU_BASE		0x12c00000
#define CAM_STATUS		0x4024
#define CAM_PWR_MASK		GENMASK(3, 0)
#define CAM_BUS_USER		0x0100
#define CAM_CSIS0_ACLK		0x2058
#define CAM_CSIS0_APB_ASYNCM	0x2028
#define CAM_CSIS0_APB_ASYNCS	0x2108
#define CAM_CSIS1_ACLK		0x2060
#define CAM_CSIS1_APB_ASYNCM	0x202c
#define CAM_CSIS1_APB_ASYNCS	0x210c
#define CAM_GATE_ON		BIT(21)
#define CAM_DMA_ACLK		0x2078
#define CAM_DMA_APB_ASYNCM	0x2038
#define CAM_DMA_APB_ASYNCS	0x2118
#define CAM_CSIS0_QCH		0x3018
#define CAM_DMA_QCH		0x3028
#define CAM_DMA_QE_QCH		0x3038
#define CAM_GATE_MANUAL		BIT(20)
#define CAM_GATE_AUTO		BIT(28)
#define CAM_QCH_REQUESTED	(BIT(0) | BIT(1))
#define CAM_SYSREG_RESET	0x12c21050
#define CAM_CSIS0_RESET		BIT(0)
#define CAM_CSIS1_RESET		BIT(2)
#define CAM_CSIS3_RESET		BIT(3)
#define CAM_CSIS0_ISOLATION	0x070c
#define CAM_PHY_ISOLATION	0x0730
#define CAM_PHY_BYPASS		BIT(0)

#define CSIS0_BASE		0x12ca0000
#define CSIS1_BASE		0x12cb0000
#define CSIS1_SIZE		0x1420
#define CSIS_VERSION		0x0000
#define CSIS_COMMON		0x0004
#define	CSIS_INTERRUPT_MASK	0x0010
#define	CSIS_INTERRUPT_SOURCE	0x0014
#define	CSIS_INTERRUPT_MASK1	0x0018
#define	CSIS_INTERRUPT_SOURCE1	0x001c
#define CSIS_ISP_CONFIG		0x0040
#define CSIS_ISP_RESOLUTION	0x0044
#define CSIS_ISP_STRIDE		0x0010
#define CSIS_FRAME_COUNTER	0x0100
#define CSIS_PHY_STATUS		0x0700
#define CSIS_PHY_COMMON		0x0704
#define CSIS_DMA_BASE		0x1000
#define CSIS_DMA_STRIDE		0x0100
#define CSIS_DMA_ACTIVE		0x0030
#define CSIS_VC_COUNT		4
#define CSIS0_VER_SM_G955N	0x05000000
#define CSIS1_VER_SM_G955N	0x03070000
#define CSIS_CMN_ENABLE		BIT(0)
#define CSIS_CMN_LANES		GENMASK(9, 8)
#define CSIS_CMN_DESKEW		BIT(12)
#define CSIS_CMN_UPDATE		GENMASK(19, 16)
#define CSIS_CMN_INTERLEAVE	GENMASK(11, 10)
#define CSIS_INTERLEAVE_VC_DT	3
#define CSIS_CMN_PHY_SELECT	BIT(21)
#define CSIS_PHY_SETTLE		GENMASK(31, 24)
#define CSIS_PHY_CLK_SETTLE	GENMASK(23, 16)
#define CSIS_PHY_LANES		GENMASK(4, 1)
#define CSIS_PHY_BYTE_CLOCK	BIT(7)
#define CSIS_PHY_CLOCK		BIT(0)
#define CSIS_ISP_PIXEL_MODE	GENMASK(13, 12)
#define CSIS_ISP_PARALLEL	BIT(11)
#define CSIS_ISP_FORMAT		GENMASK(7, 2)
#define CSIS_ISP_VC		GENMASK(1, 0)
#define CSIS_RAW10		0x2b
#define CSIS_USER		0x30
#define CSIS_VC0_START		BIT(24)
#define CSIS_VC0_END		BIT(20)
#define CSIS_RX_ERRORS		GENMASK(19, 0)
#define CSIS_DMA_DISABLE	BIT(0)
#define CSIS_DMA_UPDATE		BIT(1)
#define CSIS_DMA_COMMON_BASE	0x12ce0000
#define CSIS_DMA_COMMON_ARB	0x00
#define CSIS_DMA_COMMON_CTRL	0x08
#define CSIS_DMA_COMMON_SRAM	0x0c
#define CSIS_DMA_COMMON_MATRIX	0x10
#define CSIS_DMA_IP_PROCESSING	BIT(1)
#define CSIS_DMA_SW_RESET	BIT(0)
#define CSIS_DMA0_FMT		0x1004
#define CSIS_DMA0_SKIP		0x1008
#define CSIS_DMA0_ADDR		0x1010
#define CSIS_DMA0_ACT_FMT	0x1034
#define CSIS_DMA0_RESOL		0x1040
#define CSIS_DMA0_SEQ		0x1050
#define CSIS_DMA_DATA_CTRL	0x1400
#define CSIS_DMA_INT_MASK	0x1404
#define CSIS_DMA_INT_SOURCE	0x1408
#define CSIS_DMA_CTRL		0x1414
#define CSIS_DMA_ERROR_CODE	0x1418
#define CSIS_DMA_ABORT_DONE	BIT(16)
#define CSIS_DMA_VC0_END	BIT(8)
#define CSIS_DMA_FIFO_EVENT	BIT(12)
#define CSIS_DMA_ERRORS		(GENMASK(23, 20) | CSIS_DMA_FIFO_EVENT)
#define CSIS_DMA_RETRY_LIMIT	3
#define CSIS_DMA_PACK12		BIT(3)
#define CSIS_DMA_ADDR_COUNT	8
#define CSIS_WIDTH		1632
#define CSIS_HEIGHT		918
/* Both storage modes write four additional rows in this sensor mode. */
#define CSIS_FRONT_METADATA_ROWS	4
#define CSIS_DMA_HEIGHT		(CSIS_HEIGHT + CSIS_FRONT_METADATA_ROWS)
#define CSIS_BUFFER_BYTES	SZ_4M
#define CSIS_REAR_WIDTH		2016
#define CSIS_REAR_HEIGHT	1512
#define CSIS_REAR_MAX_ROWS	(CSIS_REAR_HEIGHT + 32)
#define CSIS_REAR_BUFFER_BYTES SZ_8M
#define CSIS_DMA_SENTINEL	0xa5

static bool rear_link;
module_param(rear_link, bool, 0400);
MODULE_PARM_DESC(rear_link, "Observe rear CSIS0 packets with DMA disabled");
static bool rear_wait_firmware;
module_param(rear_wait_firmware, bool, 0400);
MODULE_PARM_DESC(rear_wait_firmware, "Allow for the 73C3 SRAM upload during the rear link test");
static bool rear_double_bus;
module_param(rear_double_bus, bool, 0400);
MODULE_PARM_DESC(rear_double_bus, "Compare rear CSIS0 reception at 266.5 MHz");
static bool rear_capture;
module_param(rear_capture, bool, 0400);
MODULE_PARM_DESC(rear_capture, "Check rear CSIS0 RAW10 writes to a translated buffer");


static bool clock_status;
module_param(clock_status, bool, 0400);
MODULE_PARM_DESC(clock_status, "Read the three CSIS1 gates with the camera bus enabled");
static uint clock_register;
module_param(clock_register, uint, 0400);
MODULE_PARM_DESC(clock_register, "Read one selected CAM CMU mux, DMA gate or Q-channel offset");
static bool dma_common_status;
module_param(dma_common_status, bool, 0400);
MODULE_PARM_DESC(dma_common_status, "Read the CSISx4 DMA common control with its clocks held");
static bool dma_common_setup;
module_param(dma_common_setup, bool, 0400);
MODULE_PARM_DESC(dma_common_setup, "Verify and restore the stock CSISx4 DMA common settings");
static bool capture;
module_param(capture, bool, 0400);
MODULE_PARM_DESC(capture, "Check VC0 writes to a translated buffer without exporting pixels");
static bool raw10_pack12;
module_param(raw10_pack12, bool, 0400);
MODULE_PARM_DESC(raw10_pack12, "Use the stock PACK12 flag during the VC0 RAW10 test");
static bool capture_unsafe;

struct csis_capture {
	struct device *dev;
	void *pixels;
	int (*stream)(struct csis_capture *request, bool on);
	bool (*frame)(struct csis_capture *request, const void *pixels, unsigned int length);
	bool pack12;
	bool rear;
};

static int g955n_csis1_read_register(resource_size_t addr, u32 *value)
{
	void __iomem *reg;
	int ret = 0;

	if (!request_mem_region(addr, sizeof(*value), KBUILD_MODNAME))
		return -EBUSY;
	reg = ioremap(addr, sizeof(*value));
	if (reg) {
		*value = readl(reg);
		iounmap(reg);
	} else {
		ret = -ENOMEM;
	}
	release_mem_region(addr, sizeof(*value));
	return ret;
}

static int g955n_csis1_check_clocks(const u32 *offsets, size_t count)
{
	unsigned int i;
	u32 value;
	int ret;

	for (i = 0; i < count; i++) {
		ret = g955n_csis1_read_register(CAM_CMU_BASE + offsets[i], &value);
		if (ret)
			return ret;
		if (!(value & CAM_GATE_ON) ||
		    (!(value & CAM_GATE_MANUAL) && (value & CAM_GATE_AUTO))) {
			pr_info(KBUILD_MODNAME ": camera clock gate %#x is off (%#x)\n",
				offsets[i], value);
			return -EACCES;
		}
	}
	return 0;
}

static int g955n_csis1_clock_status(void)
{
	static const struct {
		u32 offset;
		const char *name;
	} gates[] = {
		{ CAM_CSIS1_ACLK, "CSIS1 ACLK" },
		{ CAM_CSIS1_APB_ASYNCM, "CSIS1 async master" },
		{ CAM_CSIS1_APB_ASYNCS, "CSIS1 async peripheral" },
	};
	unsigned int i;
	u32 value;
	int ret;

	for (i = 0; i < ARRAY_SIZE(gates); i++) {
		ret = g955n_csis1_read_register(CAM_CMU_BASE + gates[i].offset, &value);
		if (ret)
			return ret;
		pr_info(KBUILD_MODNAME ": %s=%#08x manual=%u gate=%u auto=%u\n",
			gates[i].name, value, !!(value & CAM_GATE_MANUAL),
			!!(value & CAM_GATE_ON), !!(value & CAM_GATE_AUTO));
	}
	pr_info(KBUILD_MODNAME ": CSIS1 gate snapshot complete\n");
	return 0;
}

static bool g955n_csis1_has_clock_register(uint offset)
{
	switch (offset) {
	case CAM_BUS_USER:
	case CAM_DMA_ACLK:
	case CAM_DMA_APB_ASYNCM:
	case CAM_DMA_APB_ASYNCS:
	case CAM_DMA_QCH:
	case CAM_DMA_QE_QCH:
		return true;
	default:
		return false;
	}
}

static int g955n_csis1_read_selected_clock(void)
{
	u32 value;
	int ret;

	pr_notice(KBUILD_MODNAME ": before CAM CMU register %#x\n", clock_register);
	ret = g955n_csis1_read_register(CAM_CMU_BASE + clock_register, &value);
	if (ret)
		return ret;
	pr_notice(KBUILD_MODNAME ": after CAM CMU register %#x value %#010x\n",
		  clock_register, value);
	return 0;
}

static int g955n_csis1_test(struct regmap *pmu, struct csis_capture *request, bool rear);

static int g955n_csis1_dma_common(struct regmap *pmu, struct csis_capture *request)
{
	static const u32 clocks[] = { CAM_DMA_ACLK, CAM_DMA_APB_ASYNCM, CAM_DMA_APB_ASYNCS };
	static const u32 qchannels[] = { CAM_DMA_QCH, CAM_DMA_QE_QCH };
	static const struct {
		u32 offset;
		u32 mask;
		u32 value;
	} stock[] = {
		{ CSIS_DMA_COMMON_ARB, GENMASK(3, 0), 0x6 },
		{ CSIS_DMA_COMMON_CTRL, CSIS_DMA_IP_PROCESSING, CSIS_DMA_IP_PROCESSING },
		{ CSIS_DMA_COMMON_SRAM, GENMASK(25, 16) | GENMASK(9, 0), 0x01400140 },
		{ CSIS_DMA_COMMON_MATRIX, GENMASK(4, 0), 0 },
	};
	const unsigned int size = CSIS_DMA_COMMON_MATRIX + sizeof(u32);
	u32 saved[ARRAY_SIZE(stock)];
	void __iomem *regs;
	u32 value;
	unsigned int i;
	int ret;

	ret = g955n_csis1_read_register(CAM_CMU_BASE + CAM_BUS_USER, &value);
	if (ret)
		return ret;
	if (!(value & BIT(4)))
		return -EACCES;
	ret = g955n_csis1_check_clocks(clocks, ARRAY_SIZE(clocks));
	if (ret)
		return ret;
	for (i = 0; i < ARRAY_SIZE(qchannels); i++) {
		ret = g955n_csis1_read_register(CAM_CMU_BASE + qchannels[i], &value);
		if (ret)
			return ret;
		if ((value & CAM_QCH_REQUESTED) != CAM_QCH_REQUESTED)
			return -EACCES;
	}

	pr_notice(KBUILD_MODNAME ": before CSISx4 DMA common control read\n");
	if (!request_mem_region(CSIS_DMA_COMMON_BASE, size, KBUILD_MODNAME))
		return -EBUSY;
	regs = ioremap(CSIS_DMA_COMMON_BASE, size);
	if (!regs) {
		ret = -ENOMEM;
		goto release;
	}
	value = readl(regs + CSIS_DMA_COMMON_CTRL);
	pr_notice(KBUILD_MODNAME ": CSISx4 DMA common control %#010x\n", value);
	if (!dma_common_setup && !request)
		goto unmap;
	if (value & (CSIS_DMA_IP_PROCESSING | CSIS_DMA_SW_RESET)) {
		ret = -EBUSY;
		goto unmap;
	}

	for (i = 0; i < ARRAY_SIZE(stock); i++)
		saved[i] = readl(regs + stock[i].offset);
	for (i = 0; i < ARRAY_SIZE(stock); i++) {
		value = (saved[i] & ~stock[i].mask) | stock[i].value;
		writel(value, regs + stock[i].offset);
		if ((readl(regs + stock[i].offset) & stock[i].mask) != stock[i].value) {
			ret = -EIO;
			break;
		}
	}
	if (!ret)
		pr_info(KBUILD_MODNAME ": stock CSISx4 DMA common settings read back\n");
	if (!ret && request)
		ret = g955n_csis1_test(pmu, request, request->rear);
	if (capture_unsafe)
		goto unmap;

	for (i = ARRAY_SIZE(stock); i-- > 0;) {
		writel(saved[i], regs + stock[i].offset);
		if (readl(regs + stock[i].offset) != saved[i]) {
			pr_err(KBUILD_MODNAME ": CSISx4 DMA common restore failed at %#x\n",
			       stock[i].offset);
			ret = -EIO;
		}
	}
	if (!ret)
		pr_info(KBUILD_MODNAME ": CSISx4 DMA common settings restored\n");
unmap:
	iounmap(regs);
release:
	release_mem_region(CSIS_DMA_COMMON_BASE, size);
	return ret;
}

struct csis_phy_register {
	u32 offset;
	u32 value;
};

static const struct csis_phy_register csis1_phy[] = {
	{ 0x0708, 0x000001f4 }, { 0x070c, 0x00000800 },
	{ 0x0710, 0x10001249 }, { 0x0714, 0x00500002 },
	{ 0x0718, 0x9e003e00 }, { 0x071c, 0x00000046 },
	{ 0x0720, 0xc000002c }, { 0x0724, 0x0000c000 },
};

/* Samsung CSIS v5 M4S4 settings for the four-lane rear receiver. */
static const struct csis_phy_register csis0_phy[] = {
	{ 0x0708, 0x000001f4 }, { 0x070c, 0x00000800 },
	{ 0x0710, 0x10001249 }, { 0x0714, 0x00500002 },
	{ 0x0718, 0x9e002e01 }, { 0x071c, 0x00000046 },
	{ 0x0720, 0xc000002c },
	{ 0x0748, 0x00003fea }, { 0x074c, 0x000c0000 },
	{ 0x0750, 0x00000140 },
};

struct csis_link_profile {
	const struct csis_phy_register *phy;
	size_t num_phy;
	u32 version;
	u16 width;
	u16 height;
	u8 hs_settle;
	u8 lanes;
	u8 interleave;
	u32 phy_flags;
	u32 common_flags;
};

static const struct csis_link_profile front_link = {
	.phy = csis1_phy, .num_phy = ARRAY_SIZE(csis1_phy),
	.version = CSIS1_VER_SM_G955N,
	.width = CSIS_WIDTH, .height = CSIS_HEIGHT, .hs_settle = 7, .lanes = 2,
};

static const struct csis_link_profile back_link = {
	.phy = csis0_phy, .num_phy = ARRAY_SIZE(csis0_phy),
	.version = CSIS0_VER_SM_G955N,
	.width = CSIS_REAR_WIDTH, .height = CSIS_REAR_HEIGHT, .hs_settle = 11, .lanes = 4,
	.interleave = CSIS_INTERLEAVE_VC_DT,
	.phy_flags = CSIS_PHY_BYTE_CLOCK, .common_flags = CSIS_CMN_DESKEW,
};

struct csis_snapshot {
	u32 common;
	u32 phy_common;
	u32 isp_config[CSIS_VC_COUNT];
	u32 resolution[CSIS_VC_COUNT];
	u32 dma[CSIS_VC_COUNT];
	u32 phy[ARRAY_SIZE(csis0_phy)];
};

static int g955n_csis1_arm(void __iomem *regs, struct csis_snapshot *saved,
			  const struct csis_link_profile *link)
{
	u32 value;
	unsigned int vc, i;

	value = readl(regs + CSIS_VERSION);
	if (value != link->version) {
		pr_err(KBUILD_MODNAME ": CSIS%u unexpected version %#010x\n",
		       link == &back_link ? 0 : 1, value);
		return -ENODEV;
	}
	saved->common = readl(regs + CSIS_COMMON);
	if ((saved->common & CSIS_CMN_ENABLE) ||
	    readl(regs + CSIS_INTERRUPT_MASK) || readl(regs + CSIS_INTERRUPT_MASK1) ||
	    readl(regs + CSIS_INTERRUPT_SOURCE) || readl(regs + CSIS_INTERRUPT_SOURCE1))
		return -EBUSY;
	for (vc = 0; vc < CSIS_VC_COUNT; vc++) {
		unsigned int dma = CSIS_DMA_BASE + vc * CSIS_DMA_STRIDE;

		if (readl(regs + dma + CSIS_DMA_ACTIVE) & BIT(0))
			return -EBUSY;
		saved->dma[vc] = readl(regs + dma);
	}
	saved->phy_common = readl(regs + CSIS_PHY_COMMON);

	for (vc = 0; vc < CSIS_VC_COUNT; vc++) {
		unsigned int dma = CSIS_DMA_BASE + vc * CSIS_DMA_STRIDE;

		writel((saved->dma[vc] & ~CSIS_DMA_UPDATE) | CSIS_DMA_DISABLE, regs + dma);
	}
	for (vc = 0; vc < CSIS_VC_COUNT; vc++)
		if (!(readl(regs + CSIS_DMA_BASE + vc * CSIS_DMA_STRIDE) & CSIS_DMA_DISABLE))
			goto restore_dma;

	for (i = 0; i < link->num_phy; i++) {
		saved->phy[i] = readl(regs + link->phy[i].offset);
		writel(link->phy[i].value, regs + link->phy[i].offset);
	}
	value = saved->phy_common & ~(CSIS_PHY_SETTLE | CSIS_PHY_CLK_SETTLE |
				      CSIS_PHY_LANES | CSIS_PHY_CLOCK);
	value |= FIELD_PREP(CSIS_PHY_SETTLE, link->hs_settle) | FIELD_PREP(CSIS_PHY_CLK_SETTLE, 1) |
		 FIELD_PREP(CSIS_PHY_LANES, BIT(link->lanes) - 1) | CSIS_PHY_CLOCK |
		 link->phy_flags;
	writel(value, regs + CSIS_PHY_COMMON);
	for (vc = 0; vc < (link == &back_link ? CSIS_VC_COUNT : 1); vc++) {
		/* Stock S5K2L2 maps its eight rows of USER data on virtual channel 0. */
		static const u8 formats[CSIS_VC_COUNT] = { CSIS_RAW10, CSIS_RAW10, CSIS_USER, 0 };
		static const u8 channels[CSIS_VC_COUNT] = { 0, 1, 0, 3 };
		u32 stride = vc * CSIS_ISP_STRIDE;
		u32 height = vc == 2 ? 8 : link->height;

		saved->isp_config[vc] = readl(regs + CSIS_ISP_CONFIG + stride);
		saved->resolution[vc] = readl(regs + CSIS_ISP_RESOLUTION + stride);
		value = saved->isp_config[vc] & ~(CSIS_ISP_FORMAT | CSIS_ISP_PIXEL_MODE |
						CSIS_ISP_PARALLEL | CSIS_ISP_VC);
		value |= FIELD_PREP(CSIS_ISP_FORMAT, formats[vc]) |
			 FIELD_PREP(CSIS_ISP_PIXEL_MODE, 1) |
			 FIELD_PREP(CSIS_ISP_VC, channels[vc]);
		writel(value, regs + CSIS_ISP_CONFIG + stride);
		writel((height << 16) | link->width, regs + CSIS_ISP_RESOLUTION + stride);
	}
	value = saved->common & ~(CSIS_CMN_LANES | CSIS_CMN_INTERLEAVE | CSIS_CMN_PHY_SELECT);
	value |= FIELD_PREP(CSIS_CMN_LANES, link->lanes - 1) |
		 FIELD_PREP(CSIS_CMN_UPDATE, 0xf) |
		 FIELD_PREP(CSIS_CMN_INTERLEAVE, link->interleave) | link->common_flags;
	writel(value | CSIS_CMN_ENABLE, regs + CSIS_COMMON);
	return 0;

restore_dma:
	for (vc = 0; vc < CSIS_VC_COUNT; vc++)
		writel(saved->dma[vc], regs + CSIS_DMA_BASE + vc * CSIS_DMA_STRIDE);
	return -EIO;
}

static void g955n_csis1_disarm(void __iomem *regs, const struct csis_snapshot *saved,
			       const struct csis_link_profile *link)
{
	unsigned int i;

	writel(saved->common, regs + CSIS_COMMON);
	writel(saved->phy_common, regs + CSIS_PHY_COMMON);
	for (i = 0; i < link->num_phy; i++)
		writel(saved->phy[i], regs + link->phy[i].offset);
	for (i = 0; i < (link == &back_link ? CSIS_VC_COUNT : 1); i++) {
		u32 stride = i * CSIS_ISP_STRIDE;

		writel(saved->isp_config[i], regs + CSIS_ISP_CONFIG + stride);
		writel(saved->resolution[i], regs + CSIS_ISP_RESOLUTION + stride);
	}
	for (i = 0; i < CSIS_VC_COUNT; i++)
		writel(saved->dma[i], regs + CSIS_DMA_BASE + i * CSIS_DMA_STRIDE);
	writel(readl(regs + CSIS_INTERRUPT_SOURCE), regs + CSIS_INTERRUPT_SOURCE);
	writel(readl(regs + CSIS_INTERRUPT_SOURCE1), regs + CSIS_INTERRUPT_SOURCE1);
}

static int g955n_csis1_observe(void __iomem *regs, bool rear)
{
	u32 before = readl(regs + CSIS_FRAME_COUNTER), after = before, events = 0;
	u32 first_phy = readl(regs + CSIS_PHY_STATUS), phy_and = first_phy, phy_or = first_phy;
	u32 secondary = 0;
	const unsigned int frame_goal = rear_wait_firmware ? 6 : 2;
	unsigned int i, vc, polls = rear ? 500 : 180;

	if (rear_wait_firmware)
		polls = 8000;

	if (rear)
		pr_info("g955n-csis-link-test: CSIS0 armed with all virtual-channel DMA disabled\n");
	else
		pr_info("g955n-csis1-link-test: armed with all virtual-channel DMA disabled\n");
	for (i = 0; i < polls; i++) {
		msleep(10);
		for (vc = 0; vc < CSIS_VC_COUNT; vc++)
			if (readl(regs + CSIS_DMA_BASE + vc * CSIS_DMA_STRIDE +
				  CSIS_DMA_ACTIVE) & BIT(0))
				return -EIO;
		after = readl(regs + CSIS_FRAME_COUNTER);
		events |= readl(regs + CSIS_INTERRUPT_SOURCE);
		if (rear) {
			u32 phy = readl(regs + CSIS_PHY_STATUS);

			phy_and &= phy;
			phy_or |= phy;
			secondary |= readl(regs + CSIS_INTERRUPT_SOURCE1);
		}
		if (after - before >= frame_goal && (events & (CSIS_VC0_START | CSIS_VC0_END)) ==
					  (CSIS_VC0_START | CSIS_VC0_END))
			break;
	}
	pr_info("g955n-csis-link-test: CSIS%u frames=%u start=%u end=%u errors=%08x phy=%08x\n",
		rear ? 0 : 1, after - before, !!(events & CSIS_VC0_START), !!(events & CSIS_VC0_END),
		(u32)(events & CSIS_RX_ERRORS), readl(regs + CSIS_PHY_STATUS));
	if (rear)
		pr_info("g955n-csis-link-test: CSIS0 phy-first=%08x phy-and=%08x phy-or=%08x irq1=%08x\n",
			first_phy, phy_and, phy_or, secondary);
	if (events & CSIS_RX_ERRORS)
		return -EIO;
	return i == polls ? -ETIMEDOUT : 0;
}

static void g955n_csis_sync_for_cpu(struct device *dev, struct sg_table *table,
				   dma_addr_t iova, u8 *pixels)
{
	if (table) {
		dma_sync_sgtable_for_cpu(dev, table, DMA_BIDIRECTIONAL);
		invalidate_kernel_vmap_range(pixels, CSIS_REAR_BUFFER_BYTES);
	} else {
		dma_sync_single_for_cpu(dev, iova, CSIS_BUFFER_BYTES, DMA_BIDIRECTIONAL);
	}
}

static int g955n_csis1_grab_frame(void __iomem *regs, struct csis_capture *request,
                                 struct device *dev, dma_addr_t iova, u8 *pixels,
                                 unsigned int stride, unsigned int frame_bytes,
				 struct sg_table *table)
{
	const unsigned int buffer_bytes = table ? CSIS_REAR_BUFFER_BYTES : CSIS_BUFFER_BYTES;
	const unsigned int min_rows = table ? CSIS_REAR_HEIGHT : CSIS_DMA_HEIGHT;
	const unsigned int max_rows = frame_bytes / stride;
	u32 events = 0, rx_source, dma_error, status;
	unsigned int i;
	int ret, stopped;

	ret = readl_poll_timeout(regs + CSIS_INTERRUPT_SOURCE, status,
				 status & CSIS_VC0_END, 500,
				 table && !request->stream ? 90000000 : 2000000);
	if (ret)
		return ret;
	if (!request->frame)
		pr_info(KBUILD_MODNAME ": first CSI frame source=%#08x before DMA enable\n", status);
	writel(status, regs + CSIS_INTERRUPT_SOURCE);
	/* Clear the prior stop's status while the channel is still disabled. */
	writel(readl(regs + CSIS_DMA_INT_SOURCE), regs + CSIS_DMA_INT_SOURCE);
	readl(regs + CSIS_DMA_INT_SOURCE);
	writel(CSIS_DMA_UPDATE, regs + CSIS_DMA_BASE);
	if (!request->frame)
		pr_notice(KBUILD_MODNAME ": VC0 DMA armed with all eight slots mapped\n");
	for (i = 0; i < (request->frame ? 1 : 2); i++) {
		ret = readl_poll_timeout(regs + CSIS_DMA_INT_SOURCE, status,
					 status & (CSIS_DMA_VC0_END | CSIS_DMA_ERRORS), 500, 500000);
		events |= status;
		if (ret || (status & CSIS_DMA_ERRORS))
			break;
		writel(status, regs + CSIS_DMA_INT_SOURCE);
	}
	rx_source = readl(regs + CSIS_INTERRUPT_SOURCE);
	dma_error = readl(regs + CSIS_DMA_ERROR_CODE);
	if (!request->frame)
		pr_info(KBUILD_MODNAME ": VC0 DMA completed=%u events=%#08x rx=%#08x error=%#08x\n",
			i, events, rx_source, dma_error);
	if (!request->frame)
		pr_info(KBUILD_MODNAME ": VC0 DMA active control=%#08x format=%#08x\n",
			readl(regs + CSIS_DMA_BASE + CSIS_DMA_ACTIVE), readl(regs + CSIS_DMA0_ACT_FMT));

	/* Block the next frame and wait for the DMA engine to acknowledge abort. */
	writel(CSIS_DMA_DISABLE, regs + CSIS_DMA_BASE);
	/* Only a new acknowledgement proves this abort completed. */
	writel(CSIS_DMA_ABORT_DONE, regs + CSIS_DMA_INT_SOURCE);
	readl(regs + CSIS_DMA_INT_SOURCE);
	writel(BIT(0), regs + CSIS_DMA_CTRL);
	stopped = readl_poll_timeout(regs + CSIS_DMA_INT_SOURCE, status,
				     status & CSIS_DMA_ABORT_DONE, 1000, 120000);
	stopped = stopped ?: readl_poll_timeout(regs + CSIS_DMA_BASE + CSIS_DMA_ACTIVE,
						status, !(status & BIT(0)), 1000, 120000);
	if (stopped) {
		/* Keep the IOVA valid if completion of outstanding writes is unknown. */
		capture_unsafe = true;
		pr_err(KBUILD_MODNAME ": VC0 DMA stop not confirmed, retaining mapped buffer\n");
		if (request->dev)
			__module_get(THIS_MODULE);
		return stopped;
	}
	writel(0, regs + CSIS_DMA_CTRL);
	writel(readl(regs + CSIS_DMA_INT_SOURCE), regs + CSIS_DMA_INT_SOURCE);
	if (!request->frame)
		pr_info(KBUILD_MODNAME ": VC0 DMA abort acknowledged and output inactive\n");
	if (events & CSIS_DMA_VC0_END) {
		unsigned int lines = 0;
		unsigned int extent = buffer_bytes;

		g955n_csis_sync_for_cpu(dev, table, iova, pixels);
		for (i = 0; i < frame_bytes; i += stride)
			if (memchr_inv(pixels + i, CSIS_DMA_SENTINEL, stride))
				lines++;
		while (extent && pixels[extent - 1] == CSIS_DMA_SENTINEL)
			extent--;
		if (lines < min_rows || lines > max_rows || extent > frame_bytes) {
			pr_err(KBUILD_MODNAME ": VC0 DMA extent failed: %u rows (expected %u-%u), %u bytes (expected at most %u)\n",
			       lines, min_rows, max_rows, extent, frame_bytes);
			ret = -EIO;
		} else if (!request->frame) {
			pr_info(KBUILD_MODNAME ": VC0 RAW10 %u rows at %u bytes per row, tail intact\n",
				lines, stride);
		}
		if (!ret && !request->pack12 && !request->frame) {
			const __le16 *samples = (const __le16 *)pixels;
			unsigned int outside = 0;
			u16 minimum = U16_MAX, maximum = 0;

			for (i = 0; i < min_rows * stride / sizeof(*samples); i++) {
				u16 value = le16_to_cpu(samples[i]);

				outside += value > GENMASK(9, 0);
				minimum = min(minimum, value);
				maximum = max(maximum, value);
			}
			pr_info(KBUILD_MODNAME ": VC0 little-endian samples outside 10-bit range=%u varied=%u\n",
				outside, minimum != maximum);
			if (outside || minimum == maximum)
				ret = -EIO;
		}
	}
	/*
	 * A late abort event can accompany a FIFO interrupt with no FIFO
	 * error latched. The channel is now stopped; discard this frame.
	 */
	if (request->frame && (events & CSIS_DMA_ERRORS) == CSIS_DMA_FIFO_EVENT &&
	    (events & CSIS_DMA_ABORT_DONE) && !(events & CSIS_DMA_VC0_END) &&
	    !dma_error && !(rx_source & CSIS_RX_ERRORS)) {
		g955n_csis_sync_for_cpu(dev, table, iova, pixels);
		return -EAGAIN;
	}
	if ((events & CSIS_DMA_ERRORS) || (rx_source & CSIS_RX_ERRORS)) {
		pr_err_ratelimited(KBUILD_MODNAME
			": VC0 frame error: DMA status=%#08x error=%#08x CSI status=%#08x\n",
			events, dma_error, rx_source);
		ret = -EIO;
	}
	return ret;
}

static int g955n_csis1_capture(void __iomem *regs, struct csis_capture *request)
{
	static const unsigned int offsets[] = {
		CSIS_DMA0_FMT, CSIS_DMA0_SKIP, CSIS_DMA0_RESOL, CSIS_DMA0_SEQ, CSIS_DMA_DATA_CTRL,
	};
	const unsigned int width = request->rear ? CSIS_REAR_WIDTH : CSIS_WIDTH;
	const unsigned int rows = request->rear ?
		(request->stream ? CSIS_REAR_HEIGHT : CSIS_REAR_MAX_ROWS) : CSIS_DMA_HEIGHT;
	const unsigned int stride = width * (request->pack12 ? 3 : 4) / 2;
	const unsigned int frame_bytes = rows * stride;
	/* CSIS1 places the 3H1's four embedded rows before the Bayer array. */
	const unsigned int image_offset = request->stream && !request->rear ?
		CSIS_FRONT_METADATA_ROWS * stride : 0;
	const unsigned int image_bytes = frame_bytes - image_offset;
	const u32 settings[] = { request->pack12 ? CSIS_DMA_PACK12 : 0, 0, width, 0xff, BIT(0) };
	u32 saved[ARRAY_SIZE(offsets)], addr[CSIS_DMA_ADDR_COUNT];
	struct platform_device *pdev, *cam0;
	struct iommu_domain *domain;
	struct device_node *node;
	struct device *dev;
	struct sg_table *table = NULL;
	struct page *pages = NULL;
	dma_addr_t iova;
	u8 *pixels;
	unsigned int i, retries = 0;
	int ret, stopped;
	bool streaming = false;

	if (readl(regs + CSIS_DMA_INT_MASK) || readl(regs + CSIS_DMA_INT_SOURCE) ||
	    readl(regs + CSIS_DMA_CTRL))
		return -EBUSY;
	if (request->dev) {
		dev = get_device(request->dev);
	} else {
		node = of_find_compatible_node(NULL, NULL, "samsung,sm-g955n-csis1-buffer-test");
		if (!node)
			return -ENODEV;
		pdev = of_find_device_by_node(node);
		of_node_put(node);
		if (!pdev)
			return -ENODEV;
		dev = &pdev->dev;
	}
	domain = iommu_get_domain_for_dev(dev);
	ret = -ENODEV;
	if (!domain || !iommu_is_dma_domain(domain) ||
	    dev->coherent_dma_mask != DMA_BIT_MASK(32))
		goto put;

	/* The buffer-only platform device does not take a runtime PM reference. */
	node = of_parse_phandle(dev->of_node, "iommus", 0);
	if (!node)
		goto put;
	cam0 = of_find_device_by_node(node);
	of_node_put(node);
	if (!cam0)
		goto put;
	ret = pm_runtime_resume_and_get(&cam0->dev);
	if (ret < 0)
		goto put_cam0;
	if (!pm_runtime_active(&cam0->dev)) {
		ret = -EIO;
		goto suspend_cam0;
	}
	pr_info(KBUILD_MODNAME ": CAM0 System MMU active for VC0 DMA\n");
	ret = -ENOMEM;
	if (request->rear) {
		struct sg_page_iter page;
		unsigned long offset = 0;

		table = dma_alloc_noncontiguous(dev, CSIS_REAR_BUFFER_BYTES,
						DMA_BIDIRECTIONAL, GFP_KERNEL, 0);
		if (!table)
			goto suspend_cam0;
		pixels = dma_vmap_noncontiguous(dev, CSIS_REAR_BUFFER_BYTES, table);
		if (!pixels)
			goto free_table;
		iova = sg_dma_address(table->sgl);
		ret = -ERANGE;
		if (table->nents != 1 || sg_dma_len(table->sgl) != CSIS_REAR_BUFFER_BYTES ||
		    !iova || !IS_ALIGNED(iova, 16) ||
		    iova > U32_MAX - (CSIS_REAR_BUFFER_BYTES - 1))
			goto unmap;
		for_each_sgtable_page(table, &page, 0) {
			if (offset >= CSIS_REAR_BUFFER_BYTES ||
			    iommu_iova_to_phys(domain, iova + offset) !=
			    page_to_phys(sg_page_iter_page(&page)))
				goto unmap;
			offset += PAGE_SIZE;
		}
		if (offset != CSIS_REAR_BUFFER_BYTES)
			goto unmap;
		memset(pixels, CSIS_DMA_SENTINEL, CSIS_REAR_BUFFER_BYTES);
		flush_kernel_vmap_range(pixels, CSIS_REAR_BUFFER_BYTES);
		dma_sync_sgtable_for_device(dev, table, DMA_BIDIRECTIONAL);
		goto configure;
	}

	pages = alloc_pages(GFP_KERNEL | __GFP_NOWARN, get_order(CSIS_BUFFER_BYTES));
	if (!pages)
		goto suspend_cam0;
	pixels = page_address(pages);
	memset(pixels, CSIS_DMA_SENTINEL, CSIS_BUFFER_BYTES);
	iova = dma_map_page(dev, pages, 0, CSIS_BUFFER_BYTES, DMA_BIDIRECTIONAL);
	ret = -EIO;
	if (dma_mapping_error(dev, iova))
		goto free;
	ret = -ERANGE;
	if (!iova || !IS_ALIGNED(iova, 16) || iova > U32_MAX - (CSIS_BUFFER_BYTES - 1))
		goto unmap;
	for (i = 0; i < CSIS_BUFFER_BYTES; i += PAGE_SIZE)
		if (iommu_iova_to_phys(domain, iova + i) != page_to_phys(pages) + i)
			goto unmap;

configure:
	for (i = 0; i < ARRAY_SIZE(offsets); i++)
		saved[i] = readl(regs + offsets[i]);
	for (i = 0; i < CSIS_DMA_ADDR_COUNT; i++)
		addr[i] = readl(regs + CSIS_DMA0_ADDR + i * sizeof(u32));

	ret = -EIO;
	for (i = 0; i < ARRAY_SIZE(offsets); i++) {
		writel(settings[i], regs + offsets[i]);
		if (readl(regs + offsets[i]) != settings[i])
			goto restore;
	}
	for (i = 0; i < CSIS_DMA_ADDR_COUNT; i++) {
		writel(lower_32_bits(iova), regs + CSIS_DMA0_ADDR + i * sizeof(u32));
		if (readl(regs + CSIS_DMA0_ADDR + i * sizeof(u32)) != lower_32_bits(iova))
			goto restore;
	}

	/* Keep output disabled until the sensor has delivered a complete CSI frame. */
	pr_notice(KBUILD_MODNAME ": VC0 waiting for first CSI frame with DMA disabled\n");
	if (request->stream) {
		ret = request->stream(request, true);
		if (ret)
			goto restore;
		streaming = true;
	}
	for (;;) {
		ret = g955n_csis1_grab_frame(regs, request, dev, iova, pixels, stride, frame_bytes, table);
		if (capture_unsafe) {
			if (streaming)
				request->stream(request, false);
			return ret;
		}
		if (ret == -EAGAIN && retries < CSIS_DMA_RETRY_LIMIT) {
			retries++;
			pr_warn_ratelimited(KBUILD_MODNAME
				": VC0 discarded an incomplete frame after DMA abort\n");
		} else {
			if (ret)
				break;
			retries = 0;
			if (request->pixels)
				memcpy(request->pixels, pixels + image_offset, image_bytes);
			if (!request->frame || !request->frame(request, pixels + image_offset, image_bytes))
				break;
		}
		if (table) {
			memset(pixels, CSIS_DMA_SENTINEL, CSIS_REAR_BUFFER_BYTES);
			flush_kernel_vmap_range(pixels, CSIS_REAR_BUFFER_BYTES);
			dma_sync_sgtable_for_device(dev, table, DMA_BIDIRECTIONAL);
		} else {
			memset(pixels, CSIS_DMA_SENTINEL, CSIS_BUFFER_BYTES);
			dma_sync_single_for_device(dev, iova, CSIS_BUFFER_BYTES, DMA_BIDIRECTIONAL);
		}
		writel(readl(regs + CSIS_INTERRUPT_SOURCE), regs + CSIS_INTERRUPT_SOURCE);
	}
restore:
	if (streaming) {
		stopped = request->stream(request, false);
		ret = ret ?: stopped;
	}
	for (i = 0; i < CSIS_DMA_ADDR_COUNT; i++)
		writel(addr[i], regs + CSIS_DMA0_ADDR + i * sizeof(u32));
	for (i = 0; i < ARRAY_SIZE(offsets); i++)
		writel(saved[i], regs + offsets[i]);
unmap:
	if (table) {
		dma_vunmap_noncontiguous(dev, pixels);
		goto free_table;
	}
	dma_unmap_page(dev, iova, CSIS_BUFFER_BYTES, DMA_BIDIRECTIONAL);
free:
	memzero_explicit(pixels, CSIS_BUFFER_BYTES);
	__free_pages(pages, get_order(CSIS_BUFFER_BYTES));
	goto suspend_cam0;
free_table:
	dma_free_noncontiguous(dev, CSIS_REAR_BUFFER_BYTES, table, DMA_BIDIRECTIONAL);
suspend_cam0:
	pm_runtime_put_sync(&cam0->dev);
put_cam0:
	put_device(&cam0->dev);
put:
	put_device(dev);
	return ret;
}

static int g955n_csis1_test(struct regmap *pmu, struct csis_capture *request, bool rear)
{
	static const u32 front_clocks[] = {
		CAM_CSIS1_ACLK, CAM_CSIS1_APB_ASYNCM, CAM_CSIS1_APB_ASYNCS,
	};
	static const u32 rear_clocks[] = {
		CAM_CSIS0_ACLK, CAM_CSIS0_APB_ASYNCM, CAM_CSIS0_APB_ASYNCS,
	};
	const struct csis_link_profile *link = rear ? &back_link : &front_link;
	unsigned int gate = rear ? CAM_CSIS0_ISOLATION : CAM_PHY_ISOLATION;
	u32 rst = rear ? CAM_CSIS0_RESET : CAM_CSIS1_RESET;
	resource_size_t base = rear ? CSIS0_BASE : CSIS1_BASE;
	struct csis_snapshot saved;
	void __iomem *regs, *reset;
	unsigned int bus, isolation, reset_state;
	int ret;

	ret = g955n_csis1_read_register(CAM_CMU_BASE + CAM_BUS_USER, &bus);
	if (ret)
		return ret;
	if (!(bus & BIT(4)))
		return -EACCES;
	ret = rear ? g955n_csis1_check_clocks(rear_clocks, ARRAY_SIZE(rear_clocks)) :
		g955n_csis1_check_clocks(front_clocks, ARRAY_SIZE(front_clocks));
	if (ret)
		return ret;

	if (rear) {
		u32 qch;

		ret = g955n_csis1_read_register(CAM_CMU_BASE + CAM_CSIS0_QCH, &qch);
		if (ret)
			return ret;
		pr_info(KBUILD_MODNAME ": CSIS0 Q-channel %#010x\n", qch);
	}

	ret = -EBUSY;
	if (!request_mem_region(base, CSIS1_SIZE, "g955n-csis1-link-test"))
		return ret;
	if (!request_mem_region(CAM_SYSREG_RESET, 4, "g955n-csis1-link-test"))
		goto release_csis;
	regs = ioremap(base, CSIS1_SIZE);
	reset = ioremap(CAM_SYSREG_RESET, 4);
	ret = -ENOMEM;
	if (!regs || !reset)
		goto unmap_test;

	ret = regmap_read(pmu, gate, &isolation);
	if (ret)
		goto unmap_test;
	reset_state = readl(reset);
	ret = -EBUSY;
	if (!rear && (reset_state & CAM_CSIS3_RESET) && (isolation & CAM_PHY_BYPASS))
		goto unmap_test;
	ret = regmap_update_bits(pmu, gate, CAM_PHY_BYPASS, CAM_PHY_BYPASS);
	if (ret)
		goto unmap_test;
	writel(reset_state & ~rst, reset);
	udelay(10);
	writel(reset_state | rst, reset);
	ret = g955n_csis1_arm(regs, &saved, link);
	if (!ret) {
		ret = request ? g955n_csis1_capture(regs, request) : g955n_csis1_observe(regs, rear);
		if (capture_unsafe) {
			writel(readl(reset) & ~rst, reset);
			readl(reset);
			goto unmap_test;
		}
		g955n_csis1_disarm(regs, &saved, link);
	}
	writel((readl(reset) & ~rst) | (reset_state & rst), reset);
	if (regmap_update_bits(pmu, gate, CAM_PHY_BYPASS, isolation) && !ret)
		ret = -EIO;
	if (!ret)
		pr_info("g955n-csis1-link-test: receiver and shared PHY state restored\n");

unmap_test:
	if (reset)
		iounmap(reset);
	if (regs)
		iounmap(regs);
	release_mem_region(CAM_SYSREG_RESET, 4);
release_csis:
	release_mem_region(base, CSIS1_SIZE);
	return ret;
}

static int g955n_csis1_run(struct csis_capture *request)
{
	const unsigned long probe_rate =
		(rear_double_bus || (request && request->rear && request->stream)) ?
		266500000 : 133250000;
	struct of_phandle_args spec = { .args_count = 1, .args = { CLK_DOUT_CMU_CAM_BUS } };
	struct regmap *pmu;
	struct clk *bus;
	unsigned int state;
	unsigned long initial_rate;
	int ret, restore;

	if (!of_machine_is_compatible("samsung,dream2lteks"))
		return -ENODEV;
	if (capture_unsafe)
		return -EIO;
	pmu = syscon_regmap_lookup_by_compatible("samsung,exynos8895-pmu");
	if (IS_ERR(pmu))
		return PTR_ERR(pmu);
	ret = regmap_read(pmu, CAM_STATUS, &state);
	if (ret)
		return ret;
	if ((state & CAM_PWR_MASK) != CAM_PWR_MASK)
		return -EACCES;
	spec.np = of_find_node_by_path("/soc@0/clock-controller@15a80000");
	if (!spec.np)
		return -ENODEV;
	bus = of_clk_get_from_provider(&spec);
	of_node_put(spec.np);
	if (IS_ERR(bus))
		return PTR_ERR(bus);
	initial_rate = clk_get_rate(bus);
	if (initial_rate != 33312500) {
		ret = -ERANGE;
		goto put;
	}
	if (clk_round_rate(bus, probe_rate) != probe_rate) {
		ret = -ERANGE;
		goto put;
	}
	ret = clk_set_rate_exclusive(bus, probe_rate);
	if (ret)
		goto put;
	ret = clk_prepare_enable(bus);
	if (!ret) {
		pr_info("g955n-csis1-link-test: CAM clock %lu Hz in probe window\n",
			clk_get_rate(bus));
		if (clk_get_rate(bus) != probe_rate)
			ret = -ERANGE;
		else if (clock_register)
			ret = g955n_csis1_read_selected_clock();
		else if (clock_status)
			ret = g955n_csis1_clock_status();
		else if (dma_common_status || dma_common_setup || request)
			ret = g955n_csis1_dma_common(pmu, request);
		else
			ret = g955n_csis1_test(pmu, NULL, rear_link);
		/* A failed stop requires reboot. Do not unload or release the buffer. */
		if (capture_unsafe)
			return ret;
		clk_disable_unprepare(bus);
	}
	clk_rate_exclusive_put(bus);
	restore = clk_set_rate(bus, initial_rate);
	if (restore || clk_get_rate(bus) != initial_rate)
		ret = ret ?: (restore ?: -EIO);
	else
		pr_info("g955n-csis1-link-test: CAM clock restored to %lu Hz\n", initial_rate);
put:
	clk_put(bus);
	return ret;
}

#ifdef G955N_CSIS1_MEDIA
/* CSIS0 and CSIS1 use the same CAM0 clocks, reset register and DMA aperture. */
static atomic_t cam0_video_claim = ATOMIC_INIT(0);

struct csis_video {
	struct v4l2_device v4l2;
	struct media_device media;
	struct media_pad sink;
	struct v4l2_async_notifier notifier;
	struct mutex lock;
	struct mutex sensor_lock;
	struct video_device *video;
	struct v4l2_subdev *sensor;
	struct device *dma_dev;
	u32 sensor_pad;
	bool rear;
};

static unsigned int g955n_video_width(const struct csis_video *camera)
{
	return camera->rear ? CSIS_REAR_WIDTH : CSIS_WIDTH;
}

static unsigned int g955n_video_height(const struct csis_video *camera)
{
	return camera->rear ? CSIS_REAR_HEIGHT : CSIS_HEIGHT;
}

static unsigned int g955n_video_bytes(const struct csis_video *camera)
{
	return g955n_video_width(camera) * g955n_video_height(camera) * sizeof(u16);
}

struct csis_video_capture {
	struct csis_capture request;
	struct csis_video *camera;
#ifdef G955N_CSIS1_STREAMING
	struct csis_stream *streaming;
#endif
};

static bool video;
module_param(video, bool, 0400);
MODULE_PARM_DESC(video, "Register the DT-connected V4L2 read capture device");

static int g955n_csis1_video_stream(struct csis_capture *request, bool on)
{
	struct csis_video_capture *capture = container_of(request, struct csis_video_capture, request);
	struct csis_video *camera = capture->camera;

	if (on)
		return v4l2_subdev_enable_streams(camera->sensor, camera->sensor_pad, BIT_ULL(0));
	return v4l2_subdev_disable_streams(camera->sensor, camera->sensor_pad, BIT_ULL(0));
}

#ifndef G955N_CSIS1_STREAMING
static ssize_t g955n_csis1_video_read(struct file *file, char __user *buf,
				     size_t size, loff_t *pos)
{
	struct csis_video *camera = video_drvdata(file);
	const unsigned int bytes = g955n_video_bytes(camera);
	struct csis_video_capture frame = {
		.camera = camera,
		.request.stream = g955n_csis1_video_stream,
		.request.rear = camera->rear,
	};
	ssize_t ret;

	if (!size)
		return 0;
	if (size < bytes)
		return -EINVAL;
	if (file->f_flags & O_NONBLOCK)
		return -EAGAIN;
	if (mutex_lock_interruptible(&camera->lock))
		return -ERESTARTSYS;
	ret = -ENODEV;
	if (!camera->sensor || camera->video != video_devdata(file))
		goto unlock;
	ret = -EBUSY;
	if (atomic_cmpxchg_acquire(&cam0_video_claim, 0, 1))
		goto unlock;
	frame.request.dev = camera->dma_dev;
	frame.request.pixels = kvzalloc(bytes, GFP_KERNEL);
	if (!frame.request.pixels) {
		ret = -ENOMEM;
		goto release_claim;
	}
	ret = g955n_csis1_run(&frame.request);
	if (!ret) {
		if (copy_to_user(buf, frame.request.pixels, bytes))
			ret = -EFAULT;
		else
			ret = bytes;
	}
	kvfree_sensitive(frame.request.pixels, bytes);
release_claim:
	atomic_set_release(&cam0_video_claim, 0);
unlock:
	mutex_unlock(&camera->lock);
	return ret;
}
#else
struct csis_stream {
	struct video_device video;
	struct vb2_queue queue;
	struct work_struct work;
	struct csis_video *camera;
	spinlock_t lock;
	struct list_head pending;
	unsigned int sequence;
	bool running;
};

struct csis_video_buffer {
	struct vb2_v4l2_buffer vbuf;
	struct list_head entry;
};

static int g955n_csis1_queue_setup(struct vb2_queue *q, unsigned int *buffers,
				   unsigned int *planes, unsigned int sizes[],
				   struct device *alloc_devs[])
{
	struct csis_stream *stream = vb2_get_drv_priv(q);
	unsigned int bytes = g955n_video_bytes(stream->camera);

	if (*planes)
		return *planes != 1 || sizes[0] < bytes ? -EINVAL : 0;
	*planes = 1;
	sizes[0] = bytes;
	return 0;
}

static void g955n_csis1_queue_buffer(struct vb2_buffer *vb)
{
	struct csis_stream *stream = vb2_get_drv_priv(vb->vb2_queue);
	struct csis_video_buffer *buf = container_of(to_vb2_v4l2_buffer(vb),
							    struct csis_video_buffer, vbuf);

	spin_lock(&stream->lock);
	list_add_tail(&buf->entry, &stream->pending);
	if (stream->running)
		queue_work(system_freezable_wq, &stream->work);
	spin_unlock(&stream->lock);
}

static bool g955n_csis1_deliver_frame(struct csis_capture *request, const void *pixels,
				      unsigned int size)
{
	struct csis_video_capture *frame = container_of(request, struct csis_video_capture, request);
	struct csis_stream *stream = frame->streaming;
	struct csis_video_buffer *buf;
	struct vb2_buffer *vb;
	void *target;
	bool more;

	spin_lock(&stream->lock);
	if (!stream->running || list_empty(&stream->pending)) {
		spin_unlock(&stream->lock);
		return false;
	}
	buf = list_first_entry(&stream->pending, struct csis_video_buffer, entry);
	list_del(&buf->entry);
	spin_unlock(&stream->lock);

	vb = &buf->vbuf.vb2_buf;
	target = vb2_plane_vaddr(vb, 0);
	if (target) {
		memcpy(target, pixels, size);
		vb2_set_plane_payload(vb, 0, size);
		vb->timestamp = ktime_get_ns();
		buf->vbuf.sequence = stream->sequence++;
		buf->vbuf.field = V4L2_FIELD_NONE;
	}
	vb2_buffer_done(vb, target ? VB2_BUF_STATE_DONE : VB2_BUF_STATE_ERROR);
	spin_lock(&stream->lock);
	more = stream->running && !list_empty(&stream->pending);
	spin_unlock(&stream->lock);
	return more;
}

static void g955n_csis1_capture_work(struct work_struct *work)
{
	struct csis_stream *stream = container_of(work, struct csis_stream, work);
	struct csis_video *camera = stream->camera;
	struct csis_video_capture frame = {
		.camera = camera,
		.streaming = stream,
		.request.stream = g955n_csis1_video_stream,
		.request.rear = camera->rear,
		.request.frame = g955n_csis1_deliver_frame,
	};
	bool pending;
	int ret = -ENODEV;

	spin_lock(&stream->lock);
	pending = stream->running && !list_empty(&stream->pending);
	spin_unlock(&stream->lock);
	if (!pending)
		return;

	mutex_lock(&camera->sensor_lock);
	if (camera->sensor) {
		frame.request.dev = camera->dma_dev;
		ret = g955n_csis1_run(&frame.request);
	}
	mutex_unlock(&camera->sensor_lock);
	if (ret) {
		dev_err_ratelimited(camera->v4l2.dev, "capture queue stopped: %d\n", ret);
		spin_lock(&stream->lock);
		stream->running = false;
		spin_unlock(&stream->lock);
		vb2_queue_error(&stream->queue);
	}
}

static int g955n_csis1_start_streaming(struct vb2_queue *q, unsigned int count)
{
	struct csis_stream *stream = vb2_get_drv_priv(q);
	struct csis_video_buffer *buf, *next;

	if (atomic_cmpxchg_acquire(&cam0_video_claim, 0, 1)) {
		list_for_each_entry_safe(buf, next, &stream->pending, entry) {
			list_del(&buf->entry);
			vb2_buffer_done(&buf->vbuf.vb2_buf, VB2_BUF_STATE_QUEUED);
		}
		return -EBUSY;
	}
	spin_lock(&stream->lock);
	stream->sequence = 0;
	stream->running = true;
	queue_work(system_freezable_wq, &stream->work);
	spin_unlock(&stream->lock);
	return 0;
}

static void g955n_csis1_stop_streaming(struct vb2_queue *q)
{
	struct csis_stream *stream = vb2_get_drv_priv(q);
	struct csis_video_buffer *buf, *next;

	spin_lock(&stream->lock);
	stream->running = false;
	spin_unlock(&stream->lock);
	cancel_work_sync(&stream->work);
	list_for_each_entry_safe(buf, next, &stream->pending, entry) {
		list_del(&buf->entry);
		vb2_buffer_done(&buf->vbuf.vb2_buf, VB2_BUF_STATE_ERROR);
	}
	atomic_set_release(&cam0_video_claim, 0);
}

static const struct vb2_ops g955n_csis1_queue_ops = {
	.queue_setup = g955n_csis1_queue_setup,
	.buf_queue = g955n_csis1_queue_buffer,
	.start_streaming = g955n_csis1_start_streaming,
	.stop_streaming = g955n_csis1_stop_streaming,
};

static void g955n_csis1_stream_release(struct video_device *vdev)
{
	struct csis_stream *stream = container_of(vdev, struct csis_stream, video);

	kfree(stream);
}

static struct video_device *g955n_csis1_alloc_video(struct csis_video *camera)
{
	struct csis_stream *stream;
	struct vb2_queue *q;
	int ret;

	stream = kzalloc(sizeof(*stream), GFP_KERNEL);
	if (!stream)
		return ERR_PTR(-ENOMEM);
	stream->camera = camera;
	spin_lock_init(&stream->lock);
	INIT_LIST_HEAD(&stream->pending);
	INIT_WORK(&stream->work, g955n_csis1_capture_work);
	q = &stream->queue;
	q->type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	q->io_modes = VB2_MMAP | VB2_READ;
	q->drv_priv = stream;
	q->buf_struct_size = sizeof(struct csis_video_buffer);
	q->ops = &g955n_csis1_queue_ops;
	q->mem_ops = &vb2_vmalloc_memops;
	q->lock = &camera->lock;
	q->timestamp_flags = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
	q->dev = camera->v4l2.dev;
	ret = vb2_queue_init(q);
	if (ret) {
		kfree(stream);
		return ERR_PTR(ret);
	}
	stream->video.queue = q;
	stream->video.release = g955n_csis1_stream_release;
	stream->video.device_caps = V4L2_CAP_STREAMING;
	return &stream->video;
}
#endif

static int g955n_csis1_querycap(struct file *file, void *fh, struct v4l2_capability *cap)
{
	struct csis_video *camera = video_drvdata(file);

	strscpy(cap->driver, camera->rear ? "g955n-csis0" : "g955n-csis1", sizeof(cap->driver));
	strscpy(cap->card, camera->rear ? "SM-G955N Rear Camera" : "SM-G955N Front Camera",
		sizeof(cap->card));
	strscpy(cap->bus_info, camera->rear ? "platform:12ca0000.csis" : "platform:12cb0000.csis",
		sizeof(cap->bus_info));
	return 0;
}

static int g955n_csis1_enum_fmt(struct file *file, void *fh, struct v4l2_fmtdesc *fmt)
{
	if (fmt->index)
		return -EINVAL;
	fmt->pixelformat = V4L2_PIX_FMT_SBGGR10;
	return 0;
}

static int g955n_csis1_fmt(struct file *file, void *fh, struct v4l2_format *fmt)
{
	struct csis_video *camera = video_drvdata(file);

	fmt->fmt.pix = (struct v4l2_pix_format) {
		.width = g955n_video_width(camera),
		.height = g955n_video_height(camera),
		.pixelformat = V4L2_PIX_FMT_SBGGR10,
		.field = V4L2_FIELD_NONE,
		.bytesperline = g955n_video_width(camera) * sizeof(u16),
		.sizeimage = g955n_video_bytes(camera),
		.colorspace = V4L2_COLORSPACE_RAW,
		.quantization = V4L2_QUANTIZATION_FULL_RANGE,
		.xfer_func = V4L2_XFER_FUNC_NONE,
	};
	return 0;
}

static int g955n_csis1_enum_framesizes(struct file *file, void *fh,
				       struct v4l2_frmsizeenum *size)
{
	struct csis_video *camera = video_drvdata(file);

	if (size->index || size->pixel_format != V4L2_PIX_FMT_SBGGR10)
		return -EINVAL;
	size->type = V4L2_FRMSIZE_TYPE_DISCRETE;
	size->discrete.width = g955n_video_width(camera);
	size->discrete.height = g955n_video_height(camera);
	return 0;
}

static const struct v4l2_ioctl_ops g955n_csis1_video_ioctls = {
	.vidioc_querycap = g955n_csis1_querycap,
	.vidioc_enum_fmt_vid_cap = g955n_csis1_enum_fmt,
	.vidioc_g_fmt_vid_cap = g955n_csis1_fmt,
	.vidioc_try_fmt_vid_cap = g955n_csis1_fmt,
	.vidioc_s_fmt_vid_cap = g955n_csis1_fmt,
	.vidioc_enum_framesizes = g955n_csis1_enum_framesizes,
#ifdef G955N_CSIS1_STREAMING
	.vidioc_reqbufs = vb2_ioctl_reqbufs,
	.vidioc_querybuf = vb2_ioctl_querybuf,
	.vidioc_qbuf = vb2_ioctl_qbuf,
	.vidioc_dqbuf = vb2_ioctl_dqbuf,
	.vidioc_streamon = vb2_ioctl_streamon,
	.vidioc_streamoff = vb2_ioctl_streamoff,
#endif
};

static const struct v4l2_file_operations g955n_csis1_video_fops = {
	.owner = THIS_MODULE,
	.open = v4l2_fh_open,
#ifdef G955N_CSIS1_STREAMING
	.release = vb2_fop_release,
	.read = vb2_fop_read,
	.poll = vb2_fop_poll,
	.mmap = vb2_fop_mmap,
#else
	.release = v4l2_fh_release,
	.read = g955n_csis1_video_read,
#endif
	.unlocked_ioctl = video_ioctl2,
};

static int g955n_csis1_video_bound(struct v4l2_async_notifier *notifier,
				   struct v4l2_subdev *sd, struct v4l2_async_connection *asc)
{
	struct csis_video *camera = container_of(notifier, struct csis_video, notifier);
	struct v4l2_subdev_format format = { .which = V4L2_SUBDEV_FORMAT_ACTIVE };
	int pad, ret;

	pad = media_entity_get_fwnode_pad(&sd->entity, asc->match.fwnode, MEDIA_PAD_FL_SOURCE);
	if (pad < 0)
		return pad;
	format.pad = pad;
	ret = v4l2_subdev_call_state_active(sd, pad, get_fmt, &format);
	if (ret)
		return ret;
	if (format.format.width != g955n_video_width(camera) ||
	    format.format.height != (camera->rear ? CSIS_REAR_HEIGHT : CSIS_HEIGHT) ||
	    format.format.code != MEDIA_BUS_FMT_SBGGR10_1X10)
		return -EINVAL;
	mutex_lock(&camera->lock);
	mutex_lock(&camera->sensor_lock);
	camera->sensor = sd;
	camera->sensor_pad = pad;
	mutex_unlock(&camera->sensor_lock);
	mutex_unlock(&camera->lock);
	return 0;
}

static int g955n_csis1_video_complete(struct v4l2_async_notifier *notifier)
{
	struct csis_video *camera = container_of(notifier, struct csis_video, notifier);
	struct video_device *vdev;
	int ret;

	if (camera->v4l2.mdev) {
		ret = v4l2_device_register_subdev_nodes(&camera->v4l2);
		if (ret)
			return ret;
	}

#ifdef G955N_CSIS1_STREAMING
	vdev = g955n_csis1_alloc_video(camera);
	if (IS_ERR(vdev))
		return PTR_ERR(vdev);
#else
	vdev = video_device_alloc();
	if (!vdev)
		return -ENOMEM;
	vdev->release = video_device_release;
#endif
	strscpy(vdev->name, camera->rear ? "SM-G955N CSIS0" : "SM-G955N CSIS1", sizeof(vdev->name));
	vdev->v4l2_dev = &camera->v4l2;
	vdev->fops = &g955n_csis1_video_fops;
	vdev->ioctl_ops = &g955n_csis1_video_ioctls;
	vdev->lock = &camera->lock;
	vdev->device_caps |= V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_READWRITE;
	video_set_drvdata(vdev, camera);
	if (camera->v4l2.mdev) {
		camera->sink.flags = MEDIA_PAD_FL_SINK;
		ret = media_entity_pads_init(&vdev->entity, 1, &camera->sink);
		if (ret)
			goto release;
	}

	mutex_lock(&camera->lock);
	ret = video_register_device(vdev, VFL_TYPE_VIDEO, -1);
	if (ret) {
		mutex_unlock(&camera->lock);
		goto release;
	}

	if (camera->v4l2.mdev) {
		ret = media_create_pad_link(&camera->sensor->entity,
					    camera->sensor_pad, &vdev->entity,
					    0, MEDIA_LNK_FL_ENABLED |
					    MEDIA_LNK_FL_IMMUTABLE);
		if (ret) {
			mutex_unlock(&camera->lock);
#ifdef G955N_CSIS1_STREAMING
			vb2_video_unregister_device(vdev);
#else
			video_unregister_device(vdev);
#endif
			return ret;
		}
	}

	camera->video = vdev;
	mutex_unlock(&camera->lock);
	return 0;

release:
	vdev->release(vdev);
	return ret;
}

static void g955n_csis1_video_unbind(struct v4l2_async_notifier *notifier,
				     struct v4l2_subdev *sd, struct v4l2_async_connection *asc)
{
	struct csis_video *camera = container_of(notifier, struct csis_video, notifier);
	struct video_device *vdev;

	mutex_lock(&camera->lock);
	vdev = camera->video;
	camera->video = NULL;
	mutex_unlock(&camera->lock);
#ifdef G955N_CSIS1_STREAMING
	if (vdev)
		vb2_video_unregister_device(vdev);
#else
	video_unregister_device(vdev);
#endif
	mutex_lock(&camera->lock);
	mutex_lock(&camera->sensor_lock);
	camera->sensor = NULL;
	mutex_unlock(&camera->sensor_lock);
	mutex_unlock(&camera->lock);
}

static const struct v4l2_async_notifier_operations g955n_csis1_video_notifier_ops = {
	.bound = g955n_csis1_video_bound,
	.complete = g955n_csis1_video_complete,
	.unbind = g955n_csis1_video_unbind,
};

static void g955n_csis1_video_release(struct v4l2_device *v4l2)
{
	struct csis_video *camera = container_of(v4l2, struct csis_video, v4l2);

	if (v4l2->mdev)
		media_device_cleanup(v4l2->mdev);
	mutex_destroy(&camera->lock);
	mutex_destroy(&camera->sensor_lock);
	put_device(camera->dma_dev);
	kfree(camera);
}

static struct device *g955n_camera_dma_device(struct device *dev)
{
	struct platform_device *owner;
	struct device_node *node;
	int ret;

	if (!of_property_present(dev->of_node, "samsung,cam0-dma")) {
		ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
		return ret ? ERR_PTR(ret) : get_device(dev);
	}
	node = of_parse_phandle(dev->of_node, "samsung,cam0-dma", 0);
	if (!node)
		return ERR_PTR(-EINVAL);
	if (of_property_present(dev->of_node, "iommus") ||
	    !of_device_is_compatible(node, "samsung,sm-g955n-cam0-dma") ||
	    !of_device_is_available(node)) {
		of_node_put(node);
		return ERR_PTR(-EINVAL);
	}
	owner = of_find_device_by_node(node);
	of_node_put(node);
	if (!owner)
		return ERR_PTR(-EPROBE_DEFER);
	if (!device_link_add(dev, &owner->dev, DL_FLAG_AUTOREMOVE_CONSUMER)) {
		put_device(&owner->dev);
		return ERR_PTR(-EPROBE_DEFER);
	}
	return &owner->dev;
}

static int g955n_csis1_video_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct v4l2_async_connection *asc;
	struct fwnode_handle *endpoint, *sensor_node;
	struct csis_video *camera;
	struct device *dma_dev;
	int ret;

	if (!of_machine_is_compatible("samsung,dream2lteks"))
		return -ENODEV;
	endpoint = fwnode_graph_get_next_endpoint(dev_fwnode(dev), NULL);
	if (!endpoint)
		return -ENODEV;
	camera = kzalloc(sizeof(*camera), GFP_KERNEL);
	if (!camera) {
		fwnode_handle_put(endpoint);
		return -ENOMEM;
	}
	dma_dev = g955n_camera_dma_device(dev);
	if (IS_ERR(dma_dev)) {
		fwnode_handle_put(endpoint);
		kfree(camera);
		return PTR_ERR(dma_dev);
	}
	camera->dma_dev = dma_dev;
	camera->rear = of_device_is_compatible(dev->of_node, "samsung,sm-g955n-csis0") ||
		       of_device_is_compatible(dev->of_node, "samsung,sm-g955n-csis0-lens");
	mutex_init(&camera->lock);
	mutex_init(&camera->sensor_lock);
	/* Lens ancillary links need a media device before the async bind. */
	sensor_node = fwnode_graph_get_remote_port_parent(endpoint);
	if (sensor_node && fwnode_property_present(sensor_node, "lens-focus")) {
		camera->media.dev = dev;
		strscpy(camera->media.model, "SM-G955N Rear Camera",
			sizeof(camera->media.model));
		media_device_init(&camera->media);
		camera->v4l2.mdev = &camera->media;
	}
	fwnode_handle_put(sensor_node);
	camera->v4l2.release = g955n_csis1_video_release;
	ret = v4l2_device_register(dev, &camera->v4l2);
	if (ret) {
		fwnode_handle_put(endpoint);
		g955n_csis1_video_release(&camera->v4l2);
		return ret;
	}

	if (camera->v4l2.mdev) {
		ret = media_device_register(&camera->media);
		if (ret) {
			fwnode_handle_put(endpoint);
			goto unregister_v4l2;
		}
	}

	v4l2_async_nf_init(&camera->notifier, &camera->v4l2);
	camera->notifier.ops = &g955n_csis1_video_notifier_ops;
	asc = v4l2_async_nf_add_fwnode_remote(&camera->notifier, endpoint,
					    struct v4l2_async_connection);
	fwnode_handle_put(endpoint);
	ret = IS_ERR(asc) ? PTR_ERR(asc) : v4l2_async_nf_register(&camera->notifier);
	if (!ret)
		return 0;

	v4l2_async_nf_cleanup(&camera->notifier);
	if (camera->v4l2.mdev)
		media_device_unregister(&camera->media);
unregister_v4l2:
	v4l2_device_unregister(&camera->v4l2);
	v4l2_device_put(&camera->v4l2);
	return ret;
}

static void g955n_csis1_video_remove(struct platform_device *pdev)
{
	struct v4l2_device *v4l2 = platform_get_drvdata(pdev);
	struct csis_video *camera = container_of(v4l2, struct csis_video, v4l2);

	v4l2_async_nf_unregister(&camera->notifier);
	v4l2_async_nf_cleanup(&camera->notifier);
	if (v4l2->mdev)
		media_device_unregister(&camera->media);
	v4l2_device_unregister(v4l2);
	v4l2_device_put(v4l2);
}

static const struct of_device_id g955n_csis1_video_match[] = {
	{ .compatible = "samsung,sm-g955n-csis1" },
	{ .compatible = "samsung,sm-g955n-csis0" },
#ifdef G955N_CSIS1_STREAMING
	{ .compatible = "samsung,sm-g955n-csis0-lens" },
#endif
	{ }
};

static struct platform_driver g955n_csis1_video_driver = {
	.probe = g955n_csis1_video_probe,
	.remove = g955n_csis1_video_remove,
	.driver = {
		.name = "g955n-csis1",
		.of_match_table = g955n_csis1_video_match,
	},
};

static int g955n_cam0_dma_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct iommu_domain *domain;

	if (!of_machine_is_compatible("samsung,dream2lteks"))
		return -ENODEV;
	domain = iommu_get_domain_for_dev(dev);
	if (!domain || !iommu_is_dma_domain(domain))
		return -ENODEV;
	return dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
}

static const struct of_device_id g955n_cam0_dma_match[] = {
	{ .compatible = "samsung,sm-g955n-cam0-dma" },
	{ }
};

static struct platform_driver g955n_cam0_dma_driver = {
	.probe = g955n_cam0_dma_probe,
	.driver = {
		.name = "g955n-cam0-dma",
		.of_match_table = g955n_cam0_dma_match,
		.suppress_bind_attrs = true,
	},
};

static struct platform_driver * const g955n_camera_drivers[] = {
	&g955n_cam0_dma_driver,
	&g955n_csis1_video_driver,
};
#endif

static int __init g955n_csis1_link_test(void)
{
	struct csis_capture request = { .pack12 = raw10_pack12, .rear = rear_capture };
	int modes = clock_status + dma_common_status + dma_common_setup + capture + rear_link +
		    rear_capture + !!clock_register;
	int ret;

#ifdef G955N_CSIS1_MEDIA
	if (video) {
		if (modes)
			return -EINVAL;
		return platform_register_drivers(g955n_camera_drivers,
						 ARRAY_SIZE(g955n_camera_drivers));
	}
#endif
	if (modes > 1 || (clock_register && !g955n_csis1_has_clock_register(clock_register)))
		return -EINVAL;
	if ((rear_wait_firmware || rear_double_bus) && !rear_link && !rear_capture)
		return -EINVAL;
	if (rear_capture && (!rear_wait_firmware || raw10_pack12))
		return -EINVAL;
	if ((rear_link || rear_capture) &&
	    !of_property_read_bool(of_chosen, "samsung,g955n-rear-link-probe"))
		return -EINVAL;
	ret = g955n_csis1_run(capture || rear_capture ? &request : NULL);
	/*
	 * The rear initramfs uses BusyBox insmod, which may retry a failed
	 * insertion. Keep the stopped observer loaded until recovery so
	 * that a second insertion cannot reset an active camera link.
	 */
	if ((rear_link || rear_capture) && !capture_unsafe) {
		if (ret)
			pr_warn(KBUILD_MODNAME ": rear receiver check ended with %d\n", ret);
		return 0;
	}
	/* Release the one-shot module after a stopped trial. */
	if (capture_unsafe) {
		__module_get(THIS_MODULE);
		return 0;
	}
	return ret ?: -EAGAIN;
}

#ifdef G955N_CSIS1_MEDIA
static void __exit g955n_csis1_exit(void)
{
	if (video)
		platform_unregister_drivers(g955n_camera_drivers,
					    ARRAY_SIZE(g955n_camera_drivers));
}
module_exit(g955n_csis1_exit);
#endif

module_init(g955n_csis1_link_test);
MODULE_DESCRIPTION("SM-G955N CSIS1 front camera receiver");
MODULE_LICENSE("GPL");
