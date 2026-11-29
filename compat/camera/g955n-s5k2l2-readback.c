// SPDX-License-Identifier: GPL-2.0-only
/* Cold S5K2L2 sensor identification on the SM-G955N. */
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/pinctrl/consumer.h>
#include <linux/regulator/consumer.h>
#include <linux/slab.h>

static bool stream_probe;
module_param(stream_probe, bool, 0400);
MODULE_PARM_DESC(stream_probe, "Test the stock 2016x1512 frame counter after ID");
static bool companion_readback;
module_param(companion_readback, bool, 0400);
MODULE_PARM_DESC(companion_readback, "Read the rear 73C3 ID and stream status");


#ifdef G955N_S5K2L2_SETFILE
struct g955n_s5k2l2_write {
	const u8 *data;
	u16 len;
	u16 delay_us;
};

#include "s5k2l2-setfile.generated.h"

static int g955n_rear_write(struct i2c_client *client, const u8 *data, u16 len)
{
	int ret = i2c_master_send(client, data, len);

	return ret < 0 ? ret : (ret == len ? 0 : -EIO);
}

static int g955n_rear_setfile(struct i2c_client *client,
			      const struct g955n_s5k2l2_write *writes, size_t count)
{
	size_t i;
	int ret;

	msleep(3);
	for (i = 0; i < count; i++) {
		if (writes[i].delay_us) {
			usleep_range(writes[i].delay_us, writes[i].delay_us + 100);
			continue;
		}
		ret = g955n_rear_write(client, writes[i].data, writes[i].len);
		if (ret)
			return dev_err_probe(&client->dev, ret,
					     "setfile transaction %zu failed\n", i);
	}
	return 0;
}

static int g955n_rear_frame_count(struct i2c_client *client, u8 *count)
{
	u8 address[] = { 0, 5 };
	struct i2c_msg msgs[] = {
		{ .addr = client->addr, .len = sizeof(address), .buf = address },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = 1, .buf = count },
	};
	int ret = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));

	return ret < 0 ? ret : (ret == ARRAY_SIZE(msgs) ? 0 : -EIO);
}

static int g955n_rear_test_stream(struct i2c_client *client)
{
	static const u8 start[] = { 0x01, 0x00, 0x01, 0x03 };
	static const u8 stop[] = { 0x01, 0x00, 0x00 };
	u8 previous = 0xff, count;
	unsigned int i, changes = 0;
	int ret, off;

	ret = g955n_rear_setfile(client, s5k2l2_global, ARRAY_SIZE(s5k2l2_global));
	if (ret)
		return ret;
	ret = g955n_rear_setfile(client, s5k2l2_mode, ARRAY_SIZE(s5k2l2_mode));
	if (ret)
		return ret;

	ret = g955n_rear_write(client, start, sizeof(start));
	if (!ret) {
		ret = -ETIMEDOUT;
		for (i = 0; i < 50; i++) {
			int status = g955n_rear_frame_count(client, &count);

			if (status) {
				ret = status;
				break;
			}
			if (count != 0xff && previous != 0xff && count != previous)
				changes++;
			previous = count;
			if (changes == 8) {
				ret = 0;
				break;
			}
			msleep(20);
		}
	}

	off = g955n_rear_write(client, stop, sizeof(stop));
	if (!off) {
		off = -ETIMEDOUT;
		for (i = 0; i < 50; i++) {
			int status = g955n_rear_frame_count(client, &count);

			if (status || count == 0xff) {
				off = status;
				break;
			}
			msleep(20);
		}
	}
	if (off)
		dev_err(&client->dev, "rear sensor standby not confirmed: %d\n", off);
	if (ret || off)
		return ret ?: off;
	dev_info(&client->dev, "rear 2016x1512 frame counter advanced %u times and returned to standby\n",
		 changes);
	return 0;
}
#endif

enum rear_supply {
	COMP_AVDD, COMP_IOVDD, COMP_CORE, COMP_BUCK, COMP_RET, SENSOR_AVDD,
	OIS_IOVDD, OIS_VM, OIS_VDD, AF_VDD, SENSOR_IOVDD, SENSOR_DVDD, COMP_NORET,
	NUM_SUPPLIES,
};

/* Stock cold power-on order for the C3 companion and 2L2 module. */
static const char *const supply_names[] = {
	[COMP_AVDD] = "comp-avdd",
	[COMP_IOVDD] = "comp-iovdd",
	[COMP_CORE] = "comp-core",
	[COMP_BUCK] = "comp-buck",
	[COMP_RET] = "comp-ret",
	[SENSOR_AVDD] = "avdd",
	[OIS_IOVDD] = "ois-iovdd",
	[OIS_VM] = "ois-vm",
	[OIS_VDD] = "ois-vdd",
	[AF_VDD] = "afvdd",
	[SENSOR_IOVDD] = "iovdd",
	[SENSOR_DVDD] = "dvdd",
	[COMP_NORET] = "comp-noret",
};

struct rear_probe {
	struct regulator *supply[NUM_SUPPLIES];
	struct gpio_desc *sensor_reset;
	struct gpio_desc *comp_reset;
	struct gpio_desc *ois_reset;
	struct pinctrl *pins;
	struct pinctrl_state *idle;
	struct clk_bulk_data clocks[2];
	unsigned int enabled;
	bool clocks_on;
};

static int g955n_rear_drop(struct rear_probe *rear, enum rear_supply id)
{
	if (id >= rear->enabled)
		return 0;
	return regulator_disable(rear->supply[id]);
}

static int g955n_rear_power_off(struct rear_probe *rear)
{
	static const enum rear_supply companion_off[] = {
		AF_VDD, COMP_NORET, COMP_RET, COMP_BUCK, COMP_CORE,
	};
	static const unsigned int delay[] = { 1000, 2500, 0, 1500, 2000 };
	static const enum rear_supply sensor_off[] = {
		OIS_VDD, OIS_VM, OIS_IOVDD, SENSOR_IOVDD, SENSOR_AVDD, SENSOR_DVDD,
	};
	unsigned int i;
	int ret = 0, step;

	gpiod_set_value_cansleep(rear->comp_reset, 1);
	udelay(10);
	for (i = 0; i < ARRAY_SIZE(companion_off); i++) {
		step = g955n_rear_drop(rear, companion_off[i]);
		ret = ret ?: step;
		if (delay[i] && companion_off[i] < rear->enabled)
			usleep_range(delay[i], delay[i] + 500);
	}
	gpiod_set_value_cansleep(rear->sensor_reset, 1);
	udelay(1);
	step = g955n_rear_drop(rear, COMP_IOVDD);
	ret = ret ?: step;
	step = g955n_rear_drop(rear, COMP_AVDD);
	ret = ret ?: step;
	gpiod_set_value_cansleep(rear->ois_reset, 1);

	step = pinctrl_select_state(rear->pins, rear->idle);
	ret = ret ?: step;
	if (rear->clocks_on)
		clk_bulk_disable_unprepare(ARRAY_SIZE(rear->clocks), rear->clocks);
	for (i = 0; i < ARRAY_SIZE(sensor_off); i++) {
		step = g955n_rear_drop(rear, sensor_off[i]);
		ret = ret ?: step;
	}
	return ret;
}

static int g955n_rear_get_resources(struct device *dev, struct rear_probe *rear)
{
	unsigned int i;
	int ret;

	for (i = 0; i < NUM_SUPPLIES; i++) {
		/* A missing physical regulator must never turn into a dummy. */
		rear->supply[i] = devm_regulator_get_optional(dev, supply_names[i]);
		if (IS_ERR(rear->supply[i]))
			return dev_err_probe(dev, PTR_ERR(rear->supply[i]),
					     "missing supply %s\n", supply_names[i]);
	}
	rear->sensor_reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(rear->sensor_reset))
		return PTR_ERR(rear->sensor_reset);
	rear->comp_reset = devm_gpiod_get(dev, "comp-reset", GPIOD_OUT_HIGH);
	if (IS_ERR(rear->comp_reset))
		return PTR_ERR(rear->comp_reset);
	rear->ois_reset = devm_gpiod_get(dev, "ois-reset", GPIOD_OUT_HIGH);
	if (IS_ERR(rear->ois_reset))
		return PTR_ERR(rear->ois_reset);
	rear->pins = devm_pinctrl_get(dev);
	if (IS_ERR(rear->pins))
		return PTR_ERR(rear->pins);
	rear->idle = pinctrl_lookup_state(rear->pins, PINCTRL_STATE_DEFAULT);
	if (IS_ERR(rear->idle))
		return PTR_ERR(rear->idle);
	rear->clocks[0].id = "xclk";
	rear->clocks[1].id = "comp-xclk";
	ret = devm_clk_bulk_get(dev, ARRAY_SIZE(rear->clocks), rear->clocks);
	if (ret)
		return ret;
	for (i = 0; i < ARRAY_SIZE(rear->clocks); i++)
		if (clk_get_rate(rear->clocks[i].clk) != 26000000)
			return -ERANGE;
	return 0;
}

static int g955n_rear_companion_read(struct i2c_client *client, u16 reg, u16 *value)
{
	u8 address[] = { reg >> 8, reg };
	u8 data[2];
	struct i2c_msg messages[] = {
		{ .addr = client->addr, .len = sizeof(address), .buf = address },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = sizeof(data), .buf = data },
	};
	int ret;

	ret = i2c_transfer(client->adapter, messages, ARRAY_SIZE(messages));
	if (ret != ARRAY_SIZE(messages))
		return ret < 0 ? ret : -EIO;
	*value = (data[0] << 8) | data[1];
	return 0;
}

/* The stock preprocessor driver reads these registers over control I²C. */
static int g955n_rear_companion_status(struct i2c_client *sensor)
{
	struct i2c_client *companion;
	u16 id, stream;
	int ret;

	companion = i2c_new_dummy_device(sensor->adapter, 0x3d);
	if (IS_ERR(companion))
		return PTR_ERR(companion);

	ret = g955n_rear_companion_read(companion, 0x0000, &id);
	if (!ret) {
		dev_info(&sensor->dev, "rear companion ID=%04x\n", id);
		if (id != 0x73c3)
			ret = -ENODEV;
	}
	if (!ret) {
		ret = g955n_rear_companion_read(companion, 0x6800, &stream);
		if (!ret)
			dev_info(&sensor->dev, "rear companion stream control=%04x\n", stream);
	}
	i2c_unregister_device(companion);
	return ret;
}

static int g955n_s5k2l2_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct rear_probe *rear;
	struct pinctrl_state *mclk;
	u8 address[] = { 0, 0 };
	u8 id[3];
	struct i2c_msg messages[] = {
		{ .addr = client->addr, .len = sizeof(address), .buf = address },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = sizeof(id), .buf = id },
	};
	int ret, cleanup;

	if (!of_machine_is_compatible("samsung,dream2lteks") || client->addr != 0x2d)
		return -ENODEV;
#ifndef G955N_S5K2L2_SETFILE
	if (stream_probe)
		return -EOPNOTSUPP;
#endif
	/* devm_clk_bulk_get retains the array until device resource release. */
	rear = devm_kzalloc(dev, sizeof(*rear), GFP_KERNEL);
	if (!rear)
		return -ENOMEM;
	ret = g955n_rear_get_resources(dev, rear);
	if (ret)
		return ret;
	mclk = pinctrl_lookup_state(rear->pins, "mclk");
	if (IS_ERR(mclk))
		return PTR_ERR(mclk);
	ret = clk_bulk_prepare_enable(ARRAY_SIZE(rear->clocks), rear->clocks);
	if (ret)
		return ret;
	rear->clocks_on = true;
	while (rear->enabled < NUM_SUPPLIES) {
		unsigned int i = rear->enabled;

		ret = regulator_enable(rear->supply[i]);
		if (ret) {
			dev_err_probe(dev, ret, "enable %s failed\n", supply_names[i]);
			goto off;
		}
		rear->enabled++;
		if (i == AF_VDD)
			usleep_range(2000, 2500);
	}
	ret = pinctrl_select_state(rear->pins, mclk);
	if (ret)
		goto off;
	usleep_range(10000, 10500);
	gpiod_set_value_cansleep(rear->sensor_reset, 0);
	gpiod_set_value_cansleep(rear->ois_reset, 0);
	gpiod_set_value_cansleep(rear->comp_reset, 0);
	usleep_range(1300, 1700);

	ret = i2c_transfer(client->adapter, messages, ARRAY_SIZE(messages));
	if (ret == ARRAY_SIZE(messages)) {
		dev_info(dev, "rear camera sensor ID=%02x%02x revision=%02x\n",
			 id[0], id[1], id[2]);
		ret = id[0] == 0x20 && id[1] == 0xc2 ? 0 : -ENODEV;
		if (!ret && companion_readback) {
			int status = g955n_rear_companion_status(client);

			if (status)
				dev_warn(dev, "rear companion readback failed: %d\n", status);
		}

#ifdef G955N_S5K2L2_SETFILE
		if (!ret && stream_probe) {
			ret = id[2] == 0xa3 ? g955n_rear_test_stream(client) : -ENODEV;
			if (ret)
				dev_err_probe(dev, ret, "rear sensor stream test failed\n");
		}
#endif
	} else {
		ret = ret < 0 ? ret : -EIO;
		dev_err_probe(dev, ret, "rear camera sensor register read failed\n");
	}
off:
	cleanup = g955n_rear_power_off(rear);
	if (cleanup)
		dev_err(dev, "rear camera power-off failed: %d\n", cleanup);
	else
		dev_info(dev, "rear camera power-off complete\n");
	/* This driver only identifies the sensor. It owns no stream. */
	return ret ?: cleanup;
}

static const struct of_device_id g955n_s5k2l2_of_match[] = {
	{ .compatible = "samsung,sm-g955n-s5k2l2-readback" },
	{ }
};
MODULE_DEVICE_TABLE(of, g955n_s5k2l2_of_match);

static struct i2c_driver g955n_s5k2l2_driver = {
	.driver = {
		.name = "g955n-s5k2l2-readback",
		.of_match_table = g955n_s5k2l2_of_match,
	},
	.probe = g955n_s5k2l2_probe,
};
module_i2c_driver(g955n_s5k2l2_driver);

MODULE_DESCRIPTION("SM-G955N S5K2L2 cold identification trial");
MODULE_LICENSE("GPL");
