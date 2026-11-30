// SPDX-License-Identifier: GPL-2.0-only
/* Cold S5K2L2 sensor identification on the SM-G955N. */
#include <linux/clk.h>
#include <linux/crc32.h>
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/pinctrl/consumer.h>
#include <linux/property.h>
#include <linux/regulator/consumer.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/unaligned.h>
#if defined(G955N_C3_SRAM) && defined(G955N_S5K2L2_SETFILE) && \
	IS_ENABLED(CONFIG_MEDIA_CONTROLLER) && IS_REACHABLE(CONFIG_VIDEO_DEV) && \
	IS_REACHABLE(CONFIG_V4L2_FWNODE)
#define G955N_REAR_MEDIA
#include <linux/mutex.h>
#include <media/v4l2-async.h>
#include <media/v4l2-device.h>
#include <media/v4l2-subdev.h>
#endif

static bool stream_probe;
module_param(stream_probe, bool, 0400);
MODULE_PARM_DESC(stream_probe, "Test the stock 2016x1512 frame counter after ID");
static bool companion_readback;
module_param(companion_readback, bool, 0400);
MODULE_PARM_DESC(companion_readback, "Read the rear 73C3 ID and stream status");
static bool companion_fw_check;
module_param(companion_fw_check, bool, 0400);
MODULE_PARM_DESC(companion_fw_check, "Verify stock firmware in 73C3 SRAM without starting it");
static bool companion_fw_start;
module_param(companion_fw_start, bool, 0400);
MODULE_PARM_DESC(companion_fw_start, "Start verified 73C3 firmware");
static bool companion_link_probe;
module_param(companion_link_probe, bool, 0400);
MODULE_PARM_DESC(companion_link_probe, "Test the rear sensor stream through 73C3");


#define C3_FIRMWARE "samsung/companion_fw_2l2_3h1.bin"
#define C3_FIRMWARE_BYTES 228944
#define C3_SPI_PACKET_BYTES 32
#define C3_SPI_BATCH_PACKETS 32
#define C3_CRC_ENABLE 0x6c00
#define C3_CRC_RESULT 0x6c0c
#define C3_CRC_DONE 0x6c14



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

static int g955n_rear_companion_read(struct i2c_client *client, u16 reg, u16 *value);

static int g955n_rear_companion_stream(struct i2c_client *companion, bool enable)
{
	const u8 command[] = { 0x68, 0x00, 0x00, enable };
	u16 state;
	int ret;

	ret = g955n_rear_write(companion, command, sizeof(command));
	if (ret)
		return ret;
	ret = g955n_rear_companion_read(companion, 0x6800, &state);
	if (ret)
		return ret;

	dev_info(&companion->dev, "rear companion stream control=%04x expected=%u\n", state, enable);
	return state == enable ? 0 : -EIO;
}

static int g955n_rear_start(struct i2c_client *client, struct i2c_client *companion,
			   bool raw_output)
{
	static const u8 start[] = { 0x01, 0x00, 0x01, 0x03 };
	static const u8 mode[] = { 0x00, 0x42, 0x00, 0x07 };
	/* Samsung C3 api_debug_out: forward Bayer for host processing. */
	static const u8 raw[] = { 0x00, 0x3a, 0x00, 0x99 };
	u16 output;
	int ret;

	ret = g955n_rear_setfile(client, s5k2l2_global, ARRAY_SIZE(s5k2l2_global));
	if (!ret)
		ret = g955n_rear_setfile(client, s5k2l2_mode, ARRAY_SIZE(s5k2l2_mode));
	if (ret)
		return ret;
	if (companion) {
		/* Samsung's companion mode 7 is 2016x1512 at 30 fps. */
		ret = g955n_rear_write(companion, mode, sizeof(mode));
		if (!ret && raw_output) {
			ret = g955n_rear_write(companion, raw, sizeof(raw));
			if (!ret)
				ret = g955n_rear_companion_read(companion, 0x003a, &output);
			if (!ret && output != 0x0099)
				ret = -EIO;
			if (ret)
				return dev_err_probe(&companion->dev, ret,
						     "could not select RAW Bayer output\n");
		}
		if (!ret)
			ret = g955n_rear_companion_stream(companion, true);
		if (ret)
			return ret;
		usleep_range(8000, 8500);
	}
	return g955n_rear_write(client, start, sizeof(start));
}

static int g955n_rear_stop(struct i2c_client *client, struct i2c_client *companion)
{
	static const u8 stop[] = { 0x01, 0x00, 0x00 };
	unsigned int i;
	u8 count;
	int ret, off;

	ret = g955n_rear_write(client, stop, sizeof(stop));
	if (!ret) {
		for (i = 0; i < 50; i++) {
			ret = g955n_rear_frame_count(client, &count);
			if (ret || count == 0xff)
				break;
			msleep(20);
		}
		if (i == 50)
			ret = -ETIMEDOUT;
	}
	if (companion) {
		off = g955n_rear_companion_stream(companion, false);
		ret = ret ?: off;
	}
	return ret;
}

static int g955n_rear_test_stream(struct i2c_client *client, struct i2c_client *companion)
{
	u8 previous = 0xff, count;
	unsigned int i, changes = 0;
	int ret, off;

	ret = g955n_rear_start(client, companion, false);
	if (!ret) {
		for (i = 0; i < 50; i++) {
			ret = g955n_rear_frame_count(client, &count);
			if (ret)
				break;
			if (count != 0xff && previous != 0xff && count != previous)
				changes++;
			previous = count;
			if (changes == 8)
				break;
			msleep(20);
		}
		if (i == 50)
			ret = -ETIMEDOUT;
	}
	off = g955n_rear_stop(client, companion);
	if (!ret && !off)
		dev_info(&client->dev, "rear 2016x1512 frame counter advanced %u times and returned to standby\n",
			 changes);
	return ret ?: off;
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
#ifdef G955N_REAR_MEDIA
	struct v4l2_subdev subdev;
	struct media_pad pad;
	struct mutex lock;
	struct i2c_client *companion;
#endif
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
	rear->enabled = 0;
	rear->clocks_on = false;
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

static int g955n_c3_check(struct device *sensor, struct i2c_client *companion, bool video);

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
	if (!ret && companion_fw_check && stream)
		ret = -EBUSY;
	if (!ret)
		ret = g955n_c3_check(&sensor->dev, companion, false);
#ifdef G955N_S5K2L2_SETFILE
	if (!ret && companion_link_probe)
		ret = g955n_rear_test_stream(sensor, companion);
#endif
	i2c_unregister_device(companion);
	return ret;
}

/* Stock C3 SPI1 register read uses a command followed by a two-byte reply. */
static int g955n_c3_spi_read(struct spi_device *spi, u16 address, u16 *value)
{
	const u8 command[] = { 0x03, address >> 8, address, 0xff };
	u8 reply[2];
	int ret;

	ret = spi_write_then_read(spi, command, sizeof(command), reply, sizeof(reply));
	if (!ret)
		*value = get_unaligned_be16(reply);
	return ret;
}

#ifdef G955N_C3_SRAM
static int g955n_c3_spi_write(struct spi_device *spi, u8 *packet, u16 address, u16 value)
{
	packet[0] = 0x02;
	put_unaligned_be16(address, packet + 1);
	put_unaligned_be16(value, packet + 3);
	return spi_write(spi, packet, 5);
}

static int g955n_c3_sram_crc(struct spi_device *spi, u8 *packet, u32 size, u32 *crc)
{
	/* Seed zero, start at offset zero in companion SRAM, then set length. */
	const struct {
		u16 address;
		u16 value;
	} registers[] = {
		{ 0x6c0c, 0 }, { 0x6c0e, 0 }, { 0x6c04, 0 }, { 0x6c06, 0 },
		{ 0x6c08, size }, { 0x6c0a, size >> 16 }, { C3_CRC_ENABLE, 1 },
	};
	u16 done, low, high;
	unsigned int i;
	int ret, stop;

	for (i = 0; i < ARRAY_SIZE(registers); i++) {
		ret = g955n_c3_spi_write(spi, packet, registers[i].address, registers[i].value);
		if (ret)
			return ret;
	}

	for (i = 0; i < 1000; i++) {
		ret = g955n_c3_spi_read(spi, C3_CRC_DONE, &done);
		if (ret || done == 1)
			break;
		usleep_range(1000, 1500);
	}
	stop = g955n_c3_spi_write(spi, packet, C3_CRC_ENABLE, 0);
	if (ret || stop)
		return ret ?: stop;
	if (i == 1000)
		return -ETIMEDOUT;
	ret = g955n_c3_spi_read(spi, C3_CRC_RESULT, &low);
	if (!ret)
		ret = g955n_c3_spi_read(spi, C3_CRC_RESULT + 2, &high);
	if (!ret)
		*crc = (u32)high << 16 | low;
	return ret;
}

static int g955n_c3_start_firmware(struct spi_device *spi, struct i2c_client *companion,
				 u8 *packet)
{
	u16 before, version, stream;
	unsigned int attempt;
	int ret;

	ret = g955n_c3_spi_read(spi, 0x0002, &before);
	if (ret)
		return ret;

	/* Samsung remaps the loaded SRAM before releasing the companion ARM. */
	ret = g955n_c3_spi_write(spi, packet, 0x6048, 1);
	if (!ret)
		ret = g955n_c3_spi_write(spi, packet, 0x6014, 1);
	if (ret)
		return ret;

	for (attempt = 0; attempt < 20; attempt++) {
		usleep_range(1000, 1500);
		ret = g955n_c3_spi_read(spi, 0x0002, &version);
		if (ret)
			return ret;
		if (version == 0x10a0 || version == 0x10a1)
			break;
	}
	ret = g955n_rear_companion_read(companion, 0x6800, &stream);
	if (ret)
		return ret;
	dev_info(&spi->dev, "rear companion ARM Go: version=%04x->%04x stream=%04x\n",
		 before, version, stream);
	return !stream && attempt < 20 ? 0 : -EIO;
}

static int g955n_c3_upload(struct spi_device *spi, const struct firmware *firmware)
{
	struct spi_transfer *transfers;
	u8 *packets;
	size_t offset = 0;
	ktime_t started;
	int ret = -ENOMEM;

	transfers = kcalloc(C3_SPI_BATCH_PACKETS, sizeof(*transfers), GFP_KERNEL);
	packets = kmalloc_array(C3_SPI_BATCH_PACKETS, C3_SPI_PACKET_BYTES, GFP_KERNEL);
	if (!transfers || !packets)
		goto free;

	started = ktime_get();
	while (offset < firmware->size) {
		struct spi_message message;
		unsigned int index;

		spi_message_init(&message);
		for (index = 0; index < C3_SPI_BATCH_PACKETS && offset < firmware->size; index++) {
			size_t count = min_t(size_t, firmware->size - offset,
					     C3_SPI_PACKET_BYTES - 3);
			u8 *packet = packets + index * C3_SPI_PACKET_BYTES;
			struct spi_transfer *transfer = &transfers[index];

			packet[0] = 0x02;
			put_unaligned_be16(0x6f12, packet + 1);
			memcpy(packet + 3, firmware->data + offset, count);
			offset += count;
			transfer->tx_buf = packet;
			transfer->len = count + 3;
			/* Each SRAM write begins with a fresh chip-select assertion. */
			transfer->cs_change = index + 1 < C3_SPI_BATCH_PACKETS &&
					      offset < firmware->size;
			spi_message_add_tail(transfer, &message);
		}
		ret = spi_sync(spi, &message);
		if (ret)
			goto free;
	}
	dev_info(&spi->dev, "rear companion uploaded %zu bytes to SRAM in %lld ms\n",
		 offset, ktime_ms_delta(ktime_get(), started));
free:
	kfree(packets);
	kfree(transfers);
	return ret;
}

static int g955n_c3_verify_firmware(struct spi_device *spi, struct i2c_client *companion, bool video)
{
	const struct firmware *firmware;
	u32 length, expected, actual;
	u8 *packet;
	int ret;

	ret = request_firmware_direct(&firmware, C3_FIRMWARE, &spi->dev);
	if (ret)
		return ret;
	ret = -EBADMSG;
	if (firmware->size != C3_FIRMWARE_BYTES ||
	    memcmp(firmware->data + firmware->size - 16, "F12LLKI0122", 11))
		goto release;
	length = firmware->size - sizeof(u32);
	expected = get_unaligned_le32(firmware->data + length);
	if ((crc32_le(~0U, firmware->data, length) ^ ~0U) != expected)
		goto release;

	packet = kmalloc(C3_SPI_PACKET_BYTES, GFP_KERNEL);
	if (!packet) {
		ret = -ENOMEM;
		goto release;
	}

	/* Samsung's download mode and the SRAM write port at 0x00080000. */
	ret = g955n_c3_spi_write(spi, packet, 0x0008, 1);
	if (ret)
		goto free;
	usleep_range(1000, 1500);
	ret = g955n_c3_spi_write(spi, packet, 0x6428, 0x0008);
	if (!ret)
		ret = g955n_c3_spi_write(spi, packet, 0x642a, 0);
	if (ret)
		goto free;
	ret = g955n_c3_upload(spi, firmware);
	if (ret)
		goto free;
	ret = g955n_c3_sram_crc(spi, packet, length, &actual);
	if (!ret) {
		dev_info(&spi->dev, "rear companion SRAM CRC=%08x expected=%08x\n",
			 actual, expected);
		if (actual != expected)
			ret = -EBADMSG;
	}
	if (!ret && (companion_fw_start || video))
		ret = g955n_c3_start_firmware(spi, companion, packet);
	if (!ret && (companion_link_probe || video)) {
		/* Use Samsung's no-M2M-calibration branch for packet observation. */
		ret = g955n_c3_spi_write(spi, packet, 0x0044, 0);
		if (!ret)
			ret = g955n_c3_spi_write(spi, packet, 0x0008, 1);
		if (!ret)
			ret = g955n_c3_spi_write(spi, packet, 0x6802, 1);
	}
free:
	kfree(packet);
release:
	release_firmware(firmware);
	return ret;
}

#endif

static int g955n_c3_check(struct device *sensor, struct i2c_client *companion, bool video)
{
	struct device_node *node;
	struct spi_device *spi;
	struct device *dev;
	unsigned int attempt;
	u16 id;
	int ret;

	node = of_parse_phandle(sensor->of_node, "samsung,companion-spi", 0);
	if (!node)
		return companion_fw_check ? -ENODEV : 0;
	dev = NULL;
	if (of_device_is_compatible(node, "samsung,sm-g955n-73c3"))
		dev = bus_find_device_by_of_node(&spi_bus_type, node);
	of_node_put(node);
	if (!dev)
		return -ENODEV;

	spi = to_spi_device(dev);
	for (attempt = 0; attempt < 4; attempt++) {
		ret = g955n_c3_spi_read(spi, 0x0000, &id);
		if (!ret) {
			dev_info(sensor, "rear companion SPI1 ID=%04x\n", id);
			if (id == 0x73c3)
				break;
			ret = -ENODEV;
		}
		usleep_range(1000, 1500);
	}
#ifdef G955N_C3_SRAM
	if (!ret && (companion_fw_check || video)) {
		ret = g955n_c3_verify_firmware(spi, companion, video);
		if (ret)
			dev_warn(sensor, "rear companion firmware test failed: %d\n", ret);
	}
#endif
	put_device(dev);
	return ret;
}

static int g955n_rear_power_on(struct device *dev, struct rear_probe *rear)
{
	struct pinctrl_state *mclk;
	int ret, cleanup;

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

	return 0;
off:
	cleanup = g955n_rear_power_off(rear);
	if (cleanup)
		dev_err(dev, "rear camera power-off failed: %d\n", cleanup);
	return ret;
}

#ifdef G955N_REAR_MEDIA
static int g955n_rear_verify_i2c(struct i2c_client *sensor, struct i2c_client *companion)
{
	u16 id, stream, revision;
	int ret;

	ret = g955n_rear_companion_read(sensor, 0, &id);
	if (!ret)
		ret = g955n_rear_companion_read(sensor, 2, &revision);
	if (ret)
		return ret;
	if (id != 0x20c2 || (revision >> 8) != 0xa3)
		return -ENODEV;
	ret = g955n_rear_companion_read(companion, 0, &id);
	if (ret)
		return ret;
	if (id != 0x73c3)
		return -ENODEV;
	ret = g955n_rear_companion_read(companion, 0x6800, &stream);
	return ret ?: (stream ? -EBUSY : 0);
}

static int g955n_rear_video_stream(struct v4l2_subdev *sd, int enable)
{
	struct rear_probe *rear = container_of(sd, struct rear_probe, subdev);
	struct i2c_client *client = v4l2_get_subdevdata(sd);
	struct i2c_client *companion;
	int ret, off;

	mutex_lock(&rear->lock);
	if (!enable) {
		ret = 0;
		if (!rear->companion)
			goto unlock;
		ret = g955n_rear_stop(client, rear->companion);
		i2c_unregister_device(rear->companion);
		rear->companion = NULL;
		goto power_off;
	}
	ret = -EBUSY;
	if (rear->companion)
		goto unlock;
	ret = g955n_rear_power_on(&client->dev, rear);
	if (ret)
		goto unlock;
	companion = i2c_new_dummy_device(client->adapter, 0x3d);
	if (IS_ERR(companion)) {
		ret = PTR_ERR(companion);
		goto power_off;
	}
	ret = g955n_rear_verify_i2c(client, companion);
	if (!ret)
		ret = g955n_c3_check(&client->dev, companion, true);
	if (!ret) {
		ret = g955n_rear_start(client, companion, true);
		if (ret)
			g955n_rear_stop(client, companion);
	}
	if (!ret) {
		rear->companion = companion;
		goto unlock;
	}
	i2c_unregister_device(companion);
power_off:
	off = g955n_rear_power_off(rear);
	ret = ret ?: off;
unlock:
	mutex_unlock(&rear->lock);
	return ret;
}

static int g955n_rear_video_format(struct v4l2_subdev *sd, struct v4l2_subdev_state *state,
				  struct v4l2_subdev_format *format)
{
	if (format->pad)
		return -EINVAL;
	format->format = (struct v4l2_mbus_framefmt) {
		.width = 2016,
		.height = 1512,
		.code = MEDIA_BUS_FMT_SBGGR10_1X10,
		.field = V4L2_FIELD_NONE,
		.colorspace = V4L2_COLORSPACE_RAW,
		.quantization = V4L2_QUANTIZATION_FULL_RANGE,
		.xfer_func = V4L2_XFER_FUNC_NONE,
	};
	return 0;
}

static int g955n_rear_init_state(struct v4l2_subdev *sd, struct v4l2_subdev_state *state)
{
	struct v4l2_subdev_format format = { .pad = 0 };

	g955n_rear_video_format(sd, state, &format);
	*v4l2_subdev_state_get_format(state, 0) = format.format;
	return 0;
}

static const struct v4l2_subdev_internal_ops g955n_rear_internal_ops = {
	.init_state = g955n_rear_init_state,
};

static const struct v4l2_subdev_video_ops g955n_rear_video_ops = {
	.s_stream = g955n_rear_video_stream,
};

static const struct v4l2_subdev_pad_ops g955n_rear_pad_ops = {
	.get_fmt = g955n_rear_video_format,
	.set_fmt = g955n_rear_video_format,
};

static const struct v4l2_subdev_ops g955n_rear_subdev_ops = {
	.video = &g955n_rear_video_ops,
	.pad = &g955n_rear_pad_ops,
};

static int g955n_rear_register_video(struct i2c_client *client, struct rear_probe *rear)
{
	struct v4l2_subdev *sd = &rear->subdev;
	int ret;

	if (stream_probe || companion_readback || companion_fw_check || companion_fw_start ||
	    companion_link_probe)
		return -EINVAL;
	mutex_init(&rear->lock);
	v4l2_i2c_subdev_init(sd, client, &g955n_rear_subdev_ops);
	sd->internal_ops = &g955n_rear_internal_ops;
	sd->entity.function = MEDIA_ENT_F_CAM_SENSOR;
	rear->pad.flags = MEDIA_PAD_FL_SOURCE;
	ret = media_entity_pads_init(&sd->entity, 1, &rear->pad);
	if (ret)
		return ret;
	ret = v4l2_subdev_init_finalize(sd);
	if (ret)
		goto cleanup_entity;
	ret = v4l2_async_register_subdev_sensor(sd);
	if (!ret)
		return 0;
	v4l2_subdev_cleanup(sd);
cleanup_entity:
	media_entity_cleanup(&sd->entity);
	return ret;
}
#endif

static int g955n_s5k2l2_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct rear_probe *rear;
	u8 address[] = { 0, 0 };
	u8 id[3];
	struct i2c_msg messages[] = {
		{ .addr = client->addr, .len = sizeof(address), .buf = address },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = sizeof(id), .buf = id },
	};
	int ret, cleanup;

	if (!of_machine_is_compatible("samsung,dream2lteks") || client->addr != 0x2d)
		return -ENODEV;
	if ((companion_fw_start && !companion_fw_check) ||
	    (companion_fw_check && (!companion_readback || stream_probe)) ||
	    (companion_link_probe && !companion_fw_start))
		return -EINVAL;
#ifndef G955N_C3_SRAM
	if (companion_fw_check)
		return -EOPNOTSUPP;
#endif
#ifndef G955N_S5K2L2_SETFILE
	if (stream_probe || companion_link_probe)
		return -EOPNOTSUPP;
#endif
	/* devm_clk_bulk_get retains the array until device resource release. */
	rear = devm_kzalloc(dev, sizeof(*rear), GFP_KERNEL);
	if (!rear)
		return -ENOMEM;
	ret = g955n_rear_get_resources(dev, rear);
	if (ret)
		return ret;
#ifdef G955N_REAR_MEDIA
	if (device_property_present(dev, "samsung,rear-video"))
		return g955n_rear_register_video(client, rear);
#else
	if (device_property_present(dev, "samsung,rear-video"))
		return -EOPNOTSUPP;
#endif
	ret = g955n_rear_power_on(dev, rear);
	if (ret)
		return ret;

	ret = i2c_transfer(client->adapter, messages, ARRAY_SIZE(messages));
	if (ret == ARRAY_SIZE(messages)) {
		dev_info(dev, "rear camera sensor ID=%02x%02x revision=%02x\n",
			 id[0], id[1], id[2]);
		ret = id[0] == 0x20 && id[1] == 0xc2 ? 0 : -ENODEV;
		if (!ret && companion_link_probe && id[2] != 0xa3)
			ret = -ENODEV;
		if (!ret && companion_readback) {
			int status = g955n_rear_companion_status(client);

			if (status)
				dev_warn(dev, "rear companion diagnostic failed: %d\n", status);

		}

#ifdef G955N_S5K2L2_SETFILE
		if (!ret && stream_probe) {
			ret = id[2] == 0xa3 ? g955n_rear_test_stream(client, NULL) : -ENODEV;
			if (ret)
				dev_err_probe(dev, ret, "rear sensor stream test failed\n");
		}
#endif
	} else {
		ret = ret < 0 ? ret : -EIO;
		dev_err_probe(dev, ret, "rear camera sensor register read failed\n");
	}
	cleanup = g955n_rear_power_off(rear);
	if (cleanup)
		dev_err(dev, "rear camera power-off failed: %d\n", cleanup);
	else
		dev_info(dev, "rear camera power-off complete\n");
	/* This driver only identifies the sensor. It owns no stream. */
	return ret ?: cleanup;
}

static void g955n_s5k2l2_remove(struct i2c_client *client)
{
#ifdef G955N_REAR_MEDIA
	struct v4l2_subdev *sd;

	if (!device_property_present(&client->dev, "samsung,rear-video"))
		return;
	sd = i2c_get_clientdata(client);
	v4l2_async_unregister_subdev(sd);
	g955n_rear_video_stream(sd, 0);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
#endif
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
	.remove = g955n_s5k2l2_remove,
};
module_i2c_driver(g955n_s5k2l2_driver);

MODULE_DESCRIPTION("SM-G955N S5K2L2 cold identification trial");
#ifdef G955N_C3_SRAM
MODULE_FIRMWARE(C3_FIRMWARE);
#endif
MODULE_LICENSE("GPL");
