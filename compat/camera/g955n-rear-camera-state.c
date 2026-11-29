// SPDX-License-Identifier: GPL-2.0-only
/* Read-only rear camera clock and power snapshot for the SM-G955N. */
#include <linux/clk.h>
#include <linux/i2c.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/regmap.h>

#define PERIC1_CMU_BASE		0x10800000
#define HSI2C_CAM0_GATE		0x202c
#define HSI2C_CAM0_QCH		0x3004

static int g955n_rear_i2c_clock(void)
{
	struct device_node *node;
	struct resource cmu;
	struct clk *clock;
	void __iomem *regs;
	unsigned long rate;
	u32 gate, qch;
	int ret;

	node = of_find_compatible_node(NULL, NULL, "samsung,exynos8895-cmu-peric1");
	if (!node)
		return -ENODEV;
	ret = of_address_to_resource(node, 0, &cmu);
	of_node_put(node);
	if (ret)
		return ret;
	if (cmu.start != PERIC1_CMU_BASE ||
	    resource_size(&cmu) < HSI2C_CAM0_QCH + sizeof(qch))
		return -EINVAL;

	node = of_find_node_by_path("/soc@0/i2c@10990000");
	if (!node)
		return -ENODEV;
	clock = of_clk_get_by_name(node, "hsi2c");
	of_node_put(node);
	if (IS_ERR(clock))
		return PTR_ERR(clock);
	rate = clk_get_rate(clock);
	clk_put(clock);

	/* Read the live clock provider's registers. Do not touch HSI2C MMIO. */
	regs = ioremap(cmu.start, HSI2C_CAM0_QCH + sizeof(qch));
	if (!regs)
		return -ENOMEM;
	gate = readl(regs + HSI2C_CAM0_GATE);
	qch = readl(regs + HSI2C_CAM0_QCH);
	iounmap(regs);

	pr_info("g955n-rear-camera-state: I2C rate=%lu Hz gate=%#010x qch=%#010x\n",
		rate, gate, qch);
	return 0;
}

static int g955n_rear_camera_rails(void)
{
	/* Stock S2MPB02 control registers. Reading them does not enable rails. */
	static const struct {
		const char *name;
		unsigned int reg;
	} rails[] = {
		{ "buck2-enable", 0x0d },
		{ "buck2-selector", 0x0e },
		{ "ldo1", 0x1e },
		{ "ldo2", 0x1f },
		{ "ldo3", 0x20 },
		{ "ldo4", 0x21 },
		{ "ldo7", 0x24 },
		{ "ldo8", 0x25 },
		{ "ldo9", 0x26 },
		{ "ldo11", 0x28 },
		{ "ldo12", 0x29 },
		{ "ldo14", 0x2b },
		{ "ldo15", 0x2c },
		{ "ldo17", 0x2e },
	};
	struct device_node *node;
	struct i2c_client *client;
	struct regmap *map;
	unsigned int i, value;
	int ret = -ENODEV;

	node = of_find_compatible_node(NULL, NULL, "samsung,sm-g955n-s2mpb02-torch");
	if (!node)
		return -ENODEV;
	client = i2c_find_device_by_fwnode(of_fwnode_handle(node));
	of_node_put(node);
	if (!client)
		return -ENODEV;

	device_lock(&client->dev);
	map = dev_get_regmap(&client->dev, NULL);
	if (!map)
		goto unlock;
	for (i = 0; i < ARRAY_SIZE(rails); i++) {
		ret = regmap_read(map, rails[i].reg, &value);
		if (ret)
			break;
		pr_info("g955n-rear-camera-state: S2MPB02 %s=%#04x\n",
			rails[i].name, value);
	}
unlock:
	device_unlock(&client->dev);
	put_device(&client->dev);
	return ret;
}

static int __init g955n_rear_camera_state_init(void)
{
	int ret;

	if (!of_machine_is_compatible("samsung,dream2lteks"))
		return -ENODEV;
	ret = g955n_rear_i2c_clock();
	if (ret)
		return ret;
	ret = g955n_rear_camera_rails();
	if (ret)
		return ret;
	pr_info("g955n-rear-camera-state: snapshot complete\n");

	/* Return a distinguished status without keeping a module loaded. */
	return -ECANCELED;
}
module_init(g955n_rear_camera_state_init);

MODULE_DESCRIPTION("SM-G955N rear camera clock and power snapshot");
MODULE_LICENSE("GPL");
