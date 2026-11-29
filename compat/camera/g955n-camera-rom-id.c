// SPDX-License-Identifier: GPL-2.0-only
/*
 * Classify installed Korean Dream2 camera modules without reading calibration.
 * Header locations and module signatures follow Samsung's FIMC-IS source.
 */
#include <linux/cleanup.h>
#include <linux/crc32.h>
#include <linux/ctype.h>
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/unaligned.h>

#define CAMERA_HEADER_LENGTH 5
#define DREAM2_FROM_HEADER_MAX 0x0ffc
#define DREAM2_FROM_HEADER_END 0x0024
#define DREAM2_FROM_HEADER_MODEL 0x0040
#define DREAM2_FROM_CAL_MAP 0x0060
#define DREAM2_FROM_CAL_MAP_HEADER_END 5
#define DREAM2_FROM_LEGACY_HEADER_END 0x01df
#define DREAM2_FROM_COMPANION_LY_BOUNDS 0x00e0
#define DREAM2_FROM_COMPANION_LY_CRC 0x21efc
#define DREAM2_FROM_COMPANION_FW_MAX (110 * 1024)
#define DREAM2_FROM_CRC_CHUNK 256
/* Preserve the populated controller's verified five-byte PIO reads. */
#define DREAM2_FROM_ROM_READ_MAX CAMERA_HEADER_LENGTH

static bool companion_rom_check;
module_param(companion_rom_check, bool, 0400);
MODULE_PARM_DESC(companion_rom_check, "Check the C3 firmware CRC in the rear module ROM");


struct g955n_camera_rom {
	struct regulator *supply;
	struct mutex lock;
	int (*read)(struct device *dev, u8 *header);
};

static const char *g955n_camera_model(const u8 *header, bool front)
{
	if (front) {
		if (!memcmp(header, "V08LS", CAMERA_HEADER_LENGTH))
			return "IMX320";
		if (!memcmp(header, "V08LL", CAMERA_HEADER_LENGTH))
			return "S5K3H1";
		return "unknown";
	}

	if (!memcmp(header, "F12LS", CAMERA_HEADER_LENGTH) ||
	    !memcmp(header, "F12LY", CAMERA_HEADER_LENGTH))
		return "IMX333";
	if (!memcmp(header, "F12LL", CAMERA_HEADER_LENGTH) ||
	    !memcmp(header, "F12LX", CAMERA_HEADER_LENGTH) ||
	    !memcmp(header, "E12LL", CAMERA_HEADER_LENGTH))
		return "S5K2L2";
	return "unknown";
}

static int g955n_front_read(struct device *dev, u8 *header)
{
	struct i2c_client *client = to_i2c_client(dev);
	u8 offset[] = { 0x00, 0x30 };
	struct i2c_msg msgs[] = {
		{ .addr = client->addr, .len = sizeof(offset), .buf = offset },
		{ .addr = client->addr, .flags = I2C_M_RD,
		  .len = CAMERA_HEADER_LENGTH, .buf = header },
	};
	int ret;

	ret = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
	if (ret < 0)
		return ret;
	return ret == ARRAY_SIZE(msgs) ? 0 : -EIO;
}

static int g955n_rear_rom_read(struct device *dev, u32 offset, u8 *data, size_t len)
{
	while (len) {
		const u8 command[] = { 0x03, offset >> 16, offset >> 8, offset };
		size_t count = min_t(size_t, len, DREAM2_FROM_ROM_READ_MAX);
		int ret;

		ret = spi_write_then_read(to_spi_device(dev), command, sizeof(command), data, count);
		if (ret)
			return ret;

		offset += count;
		data += count;
		len -= count;
	}
	return 0;
}

static int g955n_rear_read(struct device *dev, u8 *header)
{
	return g955n_rear_rom_read(dev, 0x40, header, CAMERA_HEADER_LENGTH);
}

/* Dream2's v001 FROM layout for the confirmed S5K2L2 and S5K3H1 pairing. */
static int g955n_check_companion_rom(struct device *dev)
{
	struct g955n_camera_rom *rom = dev_get_drvdata(dev);
	u8 data[DREAM2_FROM_CRC_CHUNK], stored_crc[4];
	u32 start, end, offset, crc, header_end, expected;
	unsigned int map_version;
	char map[5];
	int ret, shutdown;

	guard(mutex)(&rom->lock);
	ret = regulator_enable(rom->supply);
	if (ret)
		return ret;
	usleep_range(2000, 3000);
	/* The calibration map version selects the stock header CRC length. */
	ret = g955n_rear_rom_read(dev, 0, data, sizeof(data));
	if (ret)
		goto off;
	memcpy(map, data + DREAM2_FROM_CAL_MAP, sizeof(map) - 1);
	map[sizeof(map) - 1] = '\0';
	if (map[0] != 'V' || !isdigit(map[1]) || kstrtouint(map + 1, 10, &map_version)) {
		ret = -EINVAL;
		dev_warn(dev, "C3 ROM calibration map version invalid\n");
		goto off;
	}
	header_end = map_version < DREAM2_FROM_CAL_MAP_HEADER_END ?
		DREAM2_FROM_LEGACY_HEADER_END : get_unaligned_le32(data + DREAM2_FROM_HEADER_END);
	start = get_unaligned_le32(data + DREAM2_FROM_COMPANION_LY_BOUNDS);
	end = get_unaligned_le32(data + DREAM2_FROM_COMPANION_LY_BOUNDS + 4);
	ret = -ENODEV;
	if (strcmp(g955n_camera_model(data + DREAM2_FROM_HEADER_MODEL, false), "S5K2L2"))
		goto off;
	ret = -ERANGE;
	if (header_end < DREAM2_FROM_COMPANION_LY_BOUNDS + 7 ||
	    header_end >= DREAM2_FROM_HEADER_MAX) {
		dev_warn(dev, "C3 ROM header end invalid: %#x for calibration map %u\n",
			 header_end, map_version);
		goto off;
	}
	crc = crc32_le(~0U, data, min_t(size_t, header_end + 1, sizeof(data)));
	for (offset = sizeof(data); offset <= header_end;) {
		size_t length = min_t(size_t, header_end - offset + 1, sizeof(data));

		ret = g955n_rear_rom_read(dev, offset, data, length);
		if (ret)
			goto off;
		crc = crc32_le(crc, data, length);
		offset += length;
	}
	ret = g955n_rear_rom_read(dev, DREAM2_FROM_HEADER_MAX, stored_crc, sizeof(stored_crc));
	if (ret)
		goto off;
	expected = get_unaligned_le32(stored_crc);
	ret = -EBADMSG;
	if ((crc ^ ~0U) != expected) {
		dev_warn(dev, "C3 ROM header CRC mismatch for %u bytes: %#08x != %#08x\n",
			 header_end + 1, crc ^ ~0U, expected);
		goto off;
	}

	ret = -ERANGE;
	if (start <= DREAM2_FROM_HEADER_MAX || end < start ||
	    end >= DREAM2_FROM_COMPANION_LY_CRC || end - start >= DREAM2_FROM_COMPANION_FW_MAX) {
		dev_warn(dev, "C3 ROM firmware range invalid: %#x-%#x\n", start, end);
		goto off;
	}

	crc = ~0U;
	for (offset = start; offset <= end;) {
		size_t length = min_t(size_t, end - offset + 1, DREAM2_FROM_CRC_CHUNK);

		ret = g955n_rear_rom_read(dev, offset, data, length);
		if (ret)
			goto off;
		crc = crc32_le(crc, data, length);
		offset += length;
	}
	ret = g955n_rear_rom_read(dev, DREAM2_FROM_COMPANION_LY_CRC, stored_crc, sizeof(stored_crc));
	if (ret)
		goto off;
	ret = -EBADMSG;
	expected = get_unaligned_le32(stored_crc);
	if ((crc ^ ~0U) != expected) {
		dev_warn(dev, "C3 ROM firmware CRC mismatch: %#08x != %#08x\n",
			 crc ^ ~0U, expected);
		goto off;
	}

	dev_info(dev, "C3 LY firmware ROM CRC valid, %u bytes at %#08x\n",
		 end - start + 1, start);
	ret = 0;
off:
	shutdown = regulator_disable(rom->supply);
	if (shutdown)
		dev_err(dev, "cannot disable camera ROM supply: %d\n", shutdown);
	return ret ?: shutdown;
}

static ssize_t sensor_model_show(struct device *dev, struct device_attribute *attr,
				 char *buf)
{
	struct g955n_camera_rom *rom = dev_get_drvdata(dev);
	u8 header[CAMERA_HEADER_LENGTH];
	int shutdown, ret;

	guard(mutex)(&rom->lock);
	ret = regulator_enable(rom->supply);
	if (ret)
		return ret;
	usleep_range(2000, 3000);
	ret = rom->read(dev, header);
	shutdown = regulator_disable(rom->supply);
	if (shutdown) {
		dev_err_ratelimited(dev, "cannot disable camera ROM supply: %d\n", shutdown);
		return shutdown;
	}
	if (ret)
		return ret;

	return sysfs_emit(buf, "%s\n", g955n_camera_model(header, rom->read == g955n_front_read));
}
static DEVICE_ATTR_ADMIN_RO(sensor_model);

static struct attribute *g955n_camera_rom_attrs[] = {
	&dev_attr_sensor_model.attr,
	NULL,
};
ATTRIBUTE_GROUPS(g955n_camera_rom);

static int g955n_camera_rom_probe(struct device *dev,
				int (*read)(struct device *dev, u8 *header))
{
	struct g955n_camera_rom *rom;
	int voltage;

	if (!of_machine_is_compatible("samsung,dream2lteks") ||
	    !of_property_present(dev->of_node, "vcc-supply"))
		return -ENODEV;
	rom = devm_kzalloc(dev, sizeof(*rom), GFP_KERNEL);
	if (!rom)
		return -ENOMEM;
	rom->supply = devm_regulator_get(dev, "vcc");
	if (IS_ERR(rom->supply))
		return dev_err_probe(dev, PTR_ERR(rom->supply), "camera ROM supply unavailable\n");
	voltage = regulator_get_voltage(rom->supply);
	if (voltage != 1800000)
		return dev_err_probe(dev, voltage < 0 ? voltage : -EINVAL,
				     "camera ROM requires the 1.8 V rail\n");
	mutex_init(&rom->lock);
	rom->read = read;
	dev_set_drvdata(dev, rom);
	return 0;
}

static int g955n_camera_front_probe(struct i2c_client *client)
{
	if (client->addr != 0x51)
		return -ENODEV;
	return g955n_camera_rom_probe(&client->dev, g955n_front_read);
}

static int g955n_camera_rear_probe(struct spi_device *spi)
{
	int ret;

	if (spi->max_speed_hz > 1000000 || (spi->mode & (SPI_CPOL | SPI_CPHA)))
		return -EINVAL;
	ret = g955n_camera_rom_probe(&spi->dev, g955n_rear_read);
	if (ret)
		return ret;
	if (companion_rom_check) {
		ret = g955n_check_companion_rom(&spi->dev);
		if (ret)
			dev_warn(&spi->dev, "C3 firmware ROM check failed: %d\n", ret);
	}
	return 0;
}

static const struct of_device_id g955n_camera_front_ids[] = {
	{ .compatible = "samsung,sm-g955n-camera-front-rom" },
	{ }
};
MODULE_DEVICE_TABLE(of, g955n_camera_front_ids);

static const struct of_device_id g955n_camera_rear_ids[] = {
	{ .compatible = "samsung,sm-g955n-camera-rear-rom" },
	{ }
};
MODULE_DEVICE_TABLE(of, g955n_camera_rear_ids);

static const struct spi_device_id g955n_camera_rear_spi_ids[] = {
	{ "sm-g955n-camera-rear-rom" },
	{ }
};
MODULE_DEVICE_TABLE(spi, g955n_camera_rear_spi_ids);

static struct i2c_driver g955n_camera_front_driver = {
	.driver = {
		.name = "g955n-camera-front-rom",
		.of_match_table = g955n_camera_front_ids,
		.dev_groups = g955n_camera_rom_groups,
	},
	.probe = g955n_camera_front_probe,
};

static struct spi_driver g955n_camera_rear_driver = {
	.driver = {
		.name = "g955n-camera-rear-rom",
		.of_match_table = g955n_camera_rear_ids,
		.dev_groups = g955n_camera_rom_groups,
	},
	.id_table = g955n_camera_rear_spi_ids,
	.probe = g955n_camera_rear_probe,
};

static int __init g955n_camera_rom_init(void)
{
	int ret;

	ret = i2c_add_driver(&g955n_camera_front_driver);
	if (ret)
		return ret;
	ret = spi_register_driver(&g955n_camera_rear_driver);
	if (ret)
		i2c_del_driver(&g955n_camera_front_driver);
	return ret;
}

static void __exit g955n_camera_rom_exit(void)
{
	spi_unregister_driver(&g955n_camera_rear_driver);
	i2c_del_driver(&g955n_camera_front_driver);
}

module_init(g955n_camera_rom_init);
module_exit(g955n_camera_rom_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SM-G955N read-only camera module identification");
