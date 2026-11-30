// SPDX-License-Identifier: GPL-2.0-only
/*
 * SM-G955N Exynos8895 temperature monitoring.
 * Register layout and calibration follow Samsung's Exynos TMU driver.
 */
#include <linux/bitfield.h>
#include <linux/device.h>
#include <linux/hwmon.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>

#define TMU_SIZE	0x400
#define TMU_CONTROL	0x20
#define TMU_TEMP	0x40
#define TMU_CORE_EN	BIT(0)
#define TMU_TWO_POINT	BIT(23)
#define TMU_CODE	GENMASK(8, 0)
#define TMU_TRIM85	GENMASK(17, 9)

struct g955n_tmu_channel {
	const char *label;
	unsigned int block;
	unsigned int sensor;
};

static const struct g955n_tmu_channel g955n_channels[] = {
	{ "big_cpu_0", 0, 0 },
	{ "little_cpu", 0, 1 },
	{ "big_cpu_2", 0, 2 },
	{ "big_cpu_3", 0, 3 },
	{ "big_cpu_4", 0, 4 },
	{ "big_cpu_5", 0, 5 },
	{ "gpu", 1, 0 },
	{ "isp_1", 1, 1 },
	{ "isp_2", 1, 2 },
};

struct g955n_tmu {
	void __iomem *base[2];
};

static struct device *g955n_tmu_device;

static umode_t g955n_tmu_visible(const void *data, enum hwmon_sensor_types type,
				 u32 attr, int channel)
{
	return 0444;
}

static int g955n_tmu_read(struct device *dev, enum hwmon_sensor_types type,
			  u32 attr, int channel, long *value)
{
	const struct g955n_tmu_channel *input = &g955n_channels[channel];
	struct g955n_tmu *tmu = dev_get_drvdata(dev);
	void __iomem *base = tmu->base[input->block];
	unsigned int sensor = input->sensor;
	unsigned int offset, shift;
	u32 control, trim;
	bool two_point;
	int code, trim25, trim85, temperature;

	control = readl(base + TMU_CONTROL);
	if (!(control & TMU_CORE_EN) || control == U32_MAX)
		return -ENODATA;

	offset = sensor < 2 ? 0 : 4 * (1 + (sensor - 2) / 3);
	shift = 9 * (sensor < 2 ? sensor : (sensor - 2) % 3);
	code = (readl(base + TMU_TEMP + offset) >> shift) & TMU_CODE;
	two_point = readl(base) & TMU_TWO_POINT;
	trim = readl(base + sensor * sizeof(u32));
	trim25 = FIELD_GET(TMU_CODE, trim);
	trim85 = FIELD_GET(TMU_TRIM85, trim);

	if (!code || code == TMU_CODE || !trim25 ||
	    (two_point && trim85 <= trim25))
		return -ENODATA;

	temperature = (code - trim25) * (two_point ? 60000 : 1000);
	if (two_point)
		temperature /= trim85 - trim25;

	*value = temperature + 25000;
	return 0;
}

static int g955n_tmu_read_string(struct device *dev, enum hwmon_sensor_types type,
				 u32 attr, int channel, const char **label)
{
	*label = g955n_channels[channel].label;
	return 0;
}

#define G955N_TEMP	(HWMON_T_INPUT | HWMON_T_LABEL)

static const struct hwmon_channel_info * const g955n_tmu_info[] = {
	HWMON_CHANNEL_INFO(temp, G955N_TEMP, G955N_TEMP, G955N_TEMP,
			   G955N_TEMP, G955N_TEMP, G955N_TEMP,
			   G955N_TEMP, G955N_TEMP, G955N_TEMP),
	NULL
};

static const struct hwmon_ops g955n_tmu_ops = {
	.is_visible = g955n_tmu_visible,
	.read = g955n_tmu_read,
	.read_string = g955n_tmu_read_string,
};

static const struct hwmon_chip_info g955n_tmu_chip = {
	.ops = &g955n_tmu_ops,
	.info = g955n_tmu_info,
};

static int __init g955n_tmu_init(void)
{
	static const struct resource blocks[] = {
		DEFINE_RES_MEM(0x10080000, TMU_SIZE),
		DEFINE_RES_MEM(0x10084000, TMU_SIZE),
	};
	struct device *dev, *hwmon;
	struct g955n_tmu *tmu;
	unsigned int index;
	int ret;

	if (!of_machine_is_compatible("samsung,dream2lteks"))
		return -ENODEV;

	dev = root_device_register("g955n-tmu");
	if (IS_ERR(dev))
		return PTR_ERR(dev);

	tmu = devm_kzalloc(dev, sizeof(*tmu), GFP_KERNEL);
	if (!tmu) {
		ret = -ENOMEM;
		goto unregister;
	}

	for (index = 0; index < ARRAY_SIZE(blocks); index++) {
		struct resource block = blocks[index];

		tmu->base[index] = devm_ioremap_resource(dev, &block);
		if (IS_ERR(tmu->base[index])) {
			ret = PTR_ERR(tmu->base[index]);
			goto unregister;
		}
	}

	hwmon = devm_hwmon_device_register_with_info(dev, "g955n_tmu", tmu,
						  &g955n_tmu_chip, NULL);
	if (IS_ERR(hwmon)) {
		ret = PTR_ERR(hwmon);
		goto unregister;
	}

	g955n_tmu_device = dev;
	return 0;

unregister:
	root_device_unregister(dev);
	return ret;
}
module_init(g955n_tmu_init);

static void __exit g955n_tmu_exit(void)
{
	root_device_unregister(g955n_tmu_device);
}
module_exit(g955n_tmu_exit);

MODULE_DESCRIPTION("SM-G955N Exynos8895 temperature monitor");
MODULE_LICENSE("GPL");
