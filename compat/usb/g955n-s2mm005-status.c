// SPDX-License-Identifier: GPL-2.0-only
/* Samsung S2MM005 Type-C status and link bring-up on the Korean SM-G955N. */
#include <linux/bitfield.h>
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/property.h>
#include <linux/regulator/consumer.h>
#include <linux/unaligned.h>
#include <linux/usb/pd_vdo.h>
#include <linux/usb/role.h>
#include <linux/usb/typec.h>
#include <linux/usb/typec_dp.h>
#include <linux/workqueue.h>

#define S2MM005_COMMAND		0x0010
#define S2MM005_FUNC_STATE	0x0020
#define S2MM005_IRQ_STATUS	0x0030
#define S2MM005_IRQ_VDM_WORD	5
#define S2MM005_IRQ_MODES	BIT(3)
#define S2MM005_IRQ_ENTER	BIT(4)
#define S2MM005_IRQ_ATTENTION	BIT(6)
#define S2MM005_IRQ_DP_STATUS	BIT(16)
#define S2MM005_IRQ_CONFIGURE	BIT(17)
#define S2MM005_INT_CLEAR	0x01
#define S2MM005_MODE_INTERFACE	0x03
#define S2MM005_DP_CONFIGURE	0x30
#define S2MM005_ALT_START	0x31
#define S2MM005_ALT_ADVANCE	0x32
#define S2MM005_ALT_STOP	0x33
#define S2MM005_LP_STATE	0x0060
#define S2MM005_RX_DP_MODE	0x0560
#define S2MM005_RX_DP_ENTER	0x0580
#define S2MM005_RX_DP_ATTENTION	0x05c0
#define S2MM005_RX_DP_STATUS	0x0600
#define S2MM005_RX_DP_CONFIGURE	0x0620
#define S2MM005_PD_OBJECTS	GENMASK(2, 0)
#define S2MM005_PD_STATE	GENMASK(7, 0)
#define S2MM005_PD_SINK_READY	21
#define S2MM005_ATTACH_DONE	BIT(24)
#define S2MM005_IS_SOURCE	BIT(25)
#define S2MM005_IS_DFP		BIT(26)
#define S2MM005_VBUS_CC_SHORT	BIT(29)
#define S2MM005_VBUS_SBU_SHORT	BIT(30)
#define S2MM005_WATER_DET	BIT(3)
#define S2MM005_RUN_DRY		BIT(5)

static int s2mm005_read(struct i2c_client *client, u16 reg, void *data, u16 len)
{
	u8 address[2];
	struct i2c_msg messages[] = {
		{ .addr = client->addr, .len = sizeof(address), .buf = address },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = len, .buf = data },
	};
	int ret;

	/* The register address is big-endian. */
	put_unaligned_be16(reg, address);
	ret = i2c_transfer(client->adapter, messages, ARRAY_SIZE(messages));
	return ret == ARRAY_SIZE(messages) ? 0 : (ret < 0 ? ret : -EIO);
}

static int s2mm005_read_state(struct i2c_client *client, u16 reg, u32 *value)
{
	__le32 data;
	int ret;

	ret = s2mm005_read(client, reg, &data, sizeof(data));
	if (!ret)
		*value = le32_to_cpu(data);
	return ret;
}

static ssize_t port_status_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct i2c_client *client = to_i2c_client(dev);
	u32 state, low_power;
	int ret;

	ret = s2mm005_read_state(client, S2MM005_FUNC_STATE, &state);
	if (ret)
		return ret;
	ret = s2mm005_read_state(client, S2MM005_LP_STATE, &low_power);
	if (ret)
		return ret;

	return sysfs_emit(buf,
			  "pd_state=%u attached=%u source=%u dfp=%u water=%u dry=%u vbus_cc_short=%u vbus_sbu_short=%u\n",
			  (unsigned int)FIELD_GET(S2MM005_PD_STATE, state),
			  !!(state & S2MM005_ATTACH_DONE), !!(state & S2MM005_IS_SOURCE),
			  !!(state & S2MM005_IS_DFP), !!(low_power & S2MM005_WATER_DET),
			  !!(low_power & S2MM005_RUN_DRY), !!(state & S2MM005_VBUS_CC_SHORT),
			  !!(state & S2MM005_VBUS_SBU_SHORT));
}
static DEVICE_ATTR_RO(port_status);

static int s2mm005_read_dp_vdm(struct i2c_client *client, u16 reg,
			      unsigned int command, unsigned int type, u32 *vdo)
{
	/* The firmware mailboxes start with a 32-bit PD header. */
	__le32 data[3];
	u32 vdm;
	int ret;

	ret = s2mm005_read(client, reg, data, vdo ? sizeof(data) : 2 * sizeof(data[0]));
	if (ret)
		return ret;

	vdm = le32_to_cpu(data[1]);
	if (!PD_VDO_SVDM(vdm) || PD_VDO_VID(vdm) != USB_TYPEC_DP_SID ||
	    PD_VDO_CMD(vdm) != command || PD_VDO_CMDT(vdm) != type ||
	    (command != CMD_DISCOVER_MODES && !PD_VDO_OPOS(vdm)) ||
	    FIELD_GET(S2MM005_PD_OBJECTS, le32_to_cpu(data[0])) < (vdo ? 2 : 1))
		return -ENODATA;

	if (vdo)
		*vdo = le32_to_cpu(data[2]);
	return 0;
}

static int s2mm005_check_dp_attachment(struct i2c_client *client)
{
	u32 state;
	int ret;

	ret = s2mm005_read_state(client, S2MM005_FUNC_STATE, &state);
	if (ret)
		return ret;
	if (!(state & S2MM005_ATTACH_DONE) || !(state & S2MM005_IS_DFP))
		return -ENODATA;

	return 0;
}

static ssize_t dp_vdm_status_show(struct device *dev,
				  struct device_attribute *attr, char *buf)
{
	struct i2c_client *client = to_i2c_client(dev);
	u32 reply = 0, attention = 0;
	int ret, reply_ret, attention_ret;

	ret = s2mm005_check_dp_attachment(client);
	if (ret)
		return ret;

	/* These mailboxes can retain old messages and do not report live HPD. */
	reply_ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_STATUS,
					DP_CMD_STATUS_UPDATE, CMDT_RSP_ACK, &reply);
	if (reply_ret && reply_ret != -ENODATA)
		return reply_ret;
	attention_ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_ATTENTION,
					    CMD_ATTENTION, CMDT_INIT, &attention);
	if (attention_ret && attention_ret != -ENODATA)
		return attention_ret;

	return sysfs_emit(buf,
			  "status_valid=%u status_vdo=0x%08x status_hpd=%u attention_valid=%u attention_vdo=0x%08x attention_hpd=%u attention_hpd_irq=%u\n",
			  !reply_ret, reply, !!(reply & DP_STATUS_HPD_STATE),
			  !attention_ret, attention, !!(attention & DP_STATUS_HPD_STATE),
			  !!(attention & DP_STATUS_IRQ_HPD));
}
static DEVICE_ATTR_RO(dp_vdm_status);

static ssize_t dp_vdm_negotiation_show(struct device *dev,
				       struct device_attribute *attr, char *buf)
{
	struct i2c_client *client = to_i2c_client(dev);
	int ret, mode_ret, enter_ret, configure_ret;
	u32 capability = 0;

	ret = s2mm005_check_dp_attachment(client);
	if (ret)
		return ret;

	mode_ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_MODE,
				       CMD_DISCOVER_MODES, CMDT_RSP_ACK, &capability);
	if (mode_ret && mode_ret != -ENODATA)
		return mode_ret;
	enter_ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_ENTER,
					CMD_ENTER_MODE, CMDT_RSP_ACK, NULL);
	if (enter_ret && enter_ret != -ENODATA)
		return enter_ret;
	configure_ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_CONFIGURE,
					    DP_CMD_CONFIGURE, CMDT_RSP_ACK, NULL);
	if (configure_ret && configure_ret != -ENODATA)
		return configure_ret;

	return sysfs_emit(buf, "mode_ack=%u capability_vdo=0x%08x enter_ack=%u configure_ack=%u\n",
			  !mode_ret, capability, !enter_ret, !configure_ret);
}
static DEVICE_ATTR_RO(dp_vdm_negotiation);

static DEFINE_MUTEX(s2mm005_dp_lock);

static int s2mm005_command(struct i2c_client *client, const u8 *cmd, size_t len)
{
	u8 data[5];
	int ret;

	if (WARN_ON_ONCE(len > sizeof(data) - 2))
		return -EINVAL;
	put_unaligned_be16(S2MM005_COMMAND, data);
	memcpy(data + 2, cmd, len);
	ret = i2c_master_send(client, data, len + 2);
	return ret == len + 2 ? 0 : (ret < 0 ? ret : -EIO);
}

static int s2mm005_dp_command(struct i2c_client *client, u8 command)
{
	const u8 data[] = { S2MM005_MODE_INTERFACE, command };

	return s2mm005_command(client, data, sizeof(data));
}

static int s2mm005_dp_check_safe(struct i2c_client *client)
{
	u32 state, low_power;
	int ret;

	ret = s2mm005_read_state(client, S2MM005_FUNC_STATE, &state);
	if (ret)
		return ret;
	if (!(state & S2MM005_ATTACH_DONE) || !(state & S2MM005_IS_DFP))
		return -ENOTCONN;
	ret = s2mm005_read_state(client, S2MM005_LP_STATE, &low_power);
	if (ret)
		return ret;
	if (state & (S2MM005_VBUS_CC_SHORT | S2MM005_VBUS_SBU_SHORT) ||
	    !(low_power & S2MM005_RUN_DRY) || (low_power & S2MM005_WATER_DET))
		return -EPERM;
	return 0;
}

static int s2mm005_dp_wait_irq(struct i2c_client *client, u32 mask, u32 *seen)
{
	unsigned long timeout = jiffies + msecs_to_jiffies(2500);
	const u8 clear = S2MM005_INT_CLEAR;
	__le32 status[12];
	u32 pending;
	int ret;

	while ((*seen & mask) != mask) {
		ret = s2mm005_dp_check_safe(client);
		if (ret)
			return ret;
		ret = s2mm005_read(client, S2MM005_IRQ_STATUS, status, sizeof(status));
		if (ret)
			return ret;
		pending = le32_to_cpu(status[S2MM005_IRQ_VDM_WORD]);
		if (pending) {
			ret = s2mm005_command(client, &clear, sizeof(clear));
			if (ret)
				return ret;
			*seen |= pending;
			if ((*seen & mask) == mask)
				break;
		}
		if (time_after_eq(jiffies, timeout)) {
			dev_dbg(&client->dev, "DP VDM timed out, expected 0x%x, saw 0x%x\n",
				mask, *seen);
			return -ETIMEDOUT;
		}
		msleep(30);
	}

	return 0;
}

static int s2mm005_dp_pick_pin(u32 capability, bool keep_usb)
{
	u32 pins = DP_CAP_PIN_ASSIGN_UFP_D(capability);

	if (!(DP_CAP_CAPABILITY(capability) & DP_CAP_UFP_D))
		return -EOPNOTSUPP;
	if (keep_usb)
		return pins & BIT(DP_PIN_ASSIGN_D) ? BIT(DP_PIN_ASSIGN_D) : -EOPNOTSUPP;
	if (pins & BIT(DP_PIN_ASSIGN_C))
		return BIT(DP_PIN_ASSIGN_C);
	if (pins & BIT(DP_PIN_ASSIGN_E))
		return BIT(DP_PIN_ASSIGN_E);
	return pins & BIT(DP_PIN_ASSIGN_D) ? BIT(DP_PIN_ASSIGN_D) : -EOPNOTSUPP;
}

static int s2mm005_dp_try_link(struct i2c_client *client, bool keep_usb)
{
	const u8 clear = S2MM005_INT_CLEAR;
	u8 config[] = { S2MM005_MODE_INTERFACE, S2MM005_DP_CONFIGURE, 0 };
	u32 capability, status, seen = 0;
	int pin, ret, stop;

	ret = s2mm005_dp_check_safe(client);
	if (ret)
		return ret;
	/* Discard stale IRQ flags before starting an explicit link trial. */
	ret = s2mm005_command(client, &clear, sizeof(clear));
	if (ret)
		return ret;
	ret = s2mm005_dp_command(client, S2MM005_ALT_START);
	if (ret)
		return ret;

	ret = s2mm005_dp_wait_irq(client, S2MM005_IRQ_MODES, &seen);
	if (ret)
		goto stop;
	ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_MODE, CMD_DISCOVER_MODES,
				  CMDT_RSP_ACK, &capability);
	if (ret)
		goto stop;
	pin = s2mm005_dp_pick_pin(capability, keep_usb);
	if (pin < 0) {
		ret = pin;
		goto stop;
	}
	ret = s2mm005_dp_command(client, S2MM005_ALT_ADVANCE);
	if (ret)
		goto stop;
	ret = s2mm005_dp_wait_irq(client, S2MM005_IRQ_ENTER | S2MM005_IRQ_DP_STATUS, &seen);
	if (ret)
		goto stop;
	ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_ENTER, CMD_ENTER_MODE,
				  CMDT_RSP_ACK, NULL);
	if (ret)
		goto stop;
	ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_STATUS, DP_CMD_STATUS_UPDATE,
				  CMDT_RSP_ACK, &status);
	if (ret)
		goto stop;
	if (!(DP_STATUS_CONNECTION(status) & DP_STATUS_CON_UFP_D) ||
	    (status & (DP_STATUS_SWITCH_TO_USB | DP_STATUS_EXIT_DP_MODE))) {
		ret = -ENOTCONN;
		goto stop;
	}
	ret = s2mm005_dp_check_safe(client);
	if (ret)
		goto stop;
	config[2] = pin;
	ret = s2mm005_command(client, config, sizeof(config));
	if (ret)
		goto stop;
	seen = 0;
	ret = s2mm005_dp_wait_irq(client, S2MM005_IRQ_CONFIGURE, &seen);
	if (ret)
		goto stop;
	ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_CONFIGURE, DP_CMD_CONFIGURE,
				  CMDT_RSP_ACK, NULL);
	if (ret)
		goto stop;
	dev_info(&client->dev, "DP Configure ACK, pin %c, status 0x%08x\n",
		 'A' + __ffs(pin), status);
	if (!(status & DP_STATUS_HPD_STATE)) {
		ret = s2mm005_dp_wait_irq(client, S2MM005_IRQ_ATTENTION, &seen);
		if (ret)
			goto stop;
		ret = s2mm005_read_dp_vdm(client, S2MM005_RX_DP_ATTENTION,
					  CMD_ATTENTION, CMDT_INIT, &status);
		if (ret)
			goto stop;
		if (!(status & DP_STATUS_HPD_STATE)) {
			ret = -ENOLINK;
			goto stop;
		}
	}
	dev_info(&client->dev, "DP sink asserted HPD, status 0x%08x\n", status);
stop:
	stop = s2mm005_dp_command(client, S2MM005_ALT_STOP);
	if (stop)
		dev_warn(&client->dev, "could not end DP link trial: %d\n", stop);
	return ret ?: stop;
}

static ssize_t dp_link_trial_store(struct device *dev, struct device_attribute *attr,
				   const char *buf, size_t count)
{
	bool keep_usb = sysfs_streq(buf, "usb");
	int ret;

	if (!keep_usb && !sysfs_streq(buf, "display"))
		return -EINVAL;
	mutex_lock(&s2mm005_dp_lock);
	ret = s2mm005_dp_try_link(to_i2c_client(dev), keep_usb);
	mutex_unlock(&s2mm005_dp_lock);
	return ret ? ret : count;
}
static DEVICE_ATTR_WO(dp_link_trial);

static struct attribute *s2mm005_status_attrs[] = {
	&dev_attr_port_status.attr,
	&dev_attr_dp_vdm_status.attr,
	&dev_attr_dp_vdm_negotiation.attr,
	&dev_attr_dp_link_trial.attr,
	NULL,
};
ATTRIBUTE_GROUPS(s2mm005_status);

#if IS_REACHABLE(CONFIG_TYPEC)
struct s2mm005_typec {
	struct i2c_client *client;
	struct delayed_work refresh;
	struct typec_port *port;
	struct typec_partner *partner;
	struct usb_role_switch *role_switch;
	struct regulator *vbus;
	enum usb_role applied_role;
	bool vbus_enabled;
};

static bool s2mm005_host_attached(u32 state, u32 low_power)
{
	const u32 host = S2MM005_ATTACH_DONE | S2MM005_IS_DFP;

	return (state & host) == host && (state & S2MM005_PD_STATE) &&
	       !(state & (S2MM005_VBUS_CC_SHORT | S2MM005_VBUS_SBU_SHORT)) &&
	       (low_power & S2MM005_RUN_DRY) && !(low_power & S2MM005_WATER_DET);
}

static int s2mm005_set_controller_role(struct s2mm005_typec *status,
				       enum usb_role role, bool source_vbus)
{
	u32 state, low_power;
	int ret;

	if (!status->role_switch)
		return 0;

	if (!source_vbus && status->vbus_enabled) {
		ret = regulator_disable(status->vbus);
		if (ret)
			return ret;
		status->vbus_enabled = false;
	}

	if (source_vbus && !status->vbus_enabled) {
		ret = regulator_enable(status->vbus);
		if (ret)
			return ret;
		status->vbus_enabled = true;

		/* A partner can detach while the regulator is starting. */
		ret = s2mm005_read_state(status->client, S2MM005_FUNC_STATE, &state);
		ret = ret ?: s2mm005_read_state(status->client, S2MM005_LP_STATE, &low_power);
		if (ret || !(state & S2MM005_IS_SOURCE) ||
		    !s2mm005_host_attached(state, low_power)) {
			ret = ret ?: -ENOTCONN;
			goto disable_vbus;
		}
	}

	if (status->applied_role == role)
		return 0;

	ret = usb_role_switch_set_role(status->role_switch, role);
	if (ret)
		goto disable_vbus;

	status->applied_role = role;
	dev_dbg(&status->client->dev, "requested controller USB role %s\n", usb_role_string(role));
	return 0;

disable_vbus:
	if (status->vbus_enabled && !regulator_disable(status->vbus))
		status->vbus_enabled = false;
	return ret;
}

static void s2mm005_sync_controller(struct s2mm005_typec *status, u32 state)
{
	enum usb_role role = USB_ROLE_NONE;
	bool source_vbus = false;
	u32 low_power;
	int ret;

	if ((state & S2MM005_ATTACH_DONE) && (state & S2MM005_PD_STATE) &&
	    !(state & S2MM005_IS_DFP)) {
		role = USB_ROLE_DEVICE;
	} else if ((state & S2MM005_IS_DFP) &&
		   !s2mm005_read_state(status->client, S2MM005_LP_STATE, &low_power) &&
		   s2mm005_host_attached(state, low_power)) {
		if (state & S2MM005_IS_SOURCE) {
			if (status->vbus) {
				role = USB_ROLE_HOST;
				source_vbus = true;
			}
		} else if (FIELD_GET(S2MM005_PD_STATE, state) == S2MM005_PD_SINK_READY) {
			/* A powered dock can supply VBUS while the phone hosts USB. */
			role = USB_ROLE_HOST;
		}
	}

	ret = s2mm005_set_controller_role(status, role, source_vbus);
	if (ret)
		dev_warn_ratelimited(&status->client->dev, "cannot update controller USB role: %d\n",
				     ret);
}

static void s2mm005_report_typec(struct s2mm005_typec *status, u32 state)
{
	struct typec_partner_desc desc = { .accessory = TYPEC_ACCESSORY_NONE };
	struct typec_partner *partner;

	if (!(state & S2MM005_ATTACH_DONE) || !(state & S2MM005_PD_STATE)) {
		typec_unregister_partner(status->partner);
		status->partner = NULL;
		return;
	}

	typec_set_data_role(status->port, state & S2MM005_IS_DFP ? TYPEC_HOST : TYPEC_DEVICE);
	typec_set_pwr_role(status->port, state & S2MM005_IS_SOURCE ? TYPEC_SOURCE : TYPEC_SINK);
	if (status->partner)
		return;

	partner = typec_register_partner(status->port, &desc);
	if (IS_ERR(partner))
		dev_warn_ratelimited(&status->client->dev, "cannot report Type-C partner: %pe\n",
				     partner);
	else
		status->partner = partner;
}

static void s2mm005_refresh_typec(struct work_struct *work)
{
	struct s2mm005_typec *status = container_of(to_delayed_work(work),
						   struct s2mm005_typec, refresh);
	u32 state;

	if (!s2mm005_read_state(status->client, S2MM005_FUNC_STATE, &state)) {
		s2mm005_report_typec(status, state);
		s2mm005_sync_controller(status, state);
	} else if (status->applied_role == USB_ROLE_HOST) {
		s2mm005_sync_controller(status, 0);
	}
	queue_delayed_work(system_freezable_wq, &status->refresh,
			   round_jiffies_relative(2 * HZ));
}

static void s2mm005_unregister_typec(void *data)
{
	struct s2mm005_typec *status = data;

	cancel_delayed_work_sync(&status->refresh);
	s2mm005_sync_controller(status, 0);
	usb_role_switch_put(status->role_switch);
	typec_unregister_partner(status->partner);
	typec_unregister_port(status->port);
}

static int s2mm005_register_typec(struct i2c_client *client, u32 state)
{
	const struct typec_capability cap = {
		.type = TYPEC_PORT_DRP,
		.data = TYPEC_PORT_DRD,
		.prefer_role = TYPEC_NO_PREFERRED_ROLE,
	};
	struct device *dev = &client->dev;
	struct s2mm005_typec *status;
	int ret;

	status = devm_kzalloc(dev, sizeof(*status), GFP_KERNEL);
	if (!status)
		return -ENOMEM;

	status->client = client;
	if (device_property_present(dev, "vbus-supply")) {
		status->vbus = devm_regulator_get_optional(dev, "vbus");
		if (IS_ERR(status->vbus))
			return dev_err_probe(dev, PTR_ERR(status->vbus), "cannot get VBUS supply\n");
	}

	status->role_switch = usb_role_switch_get(dev);
	if (IS_ERR(status->role_switch))
		return dev_err_probe(dev, PTR_ERR(status->role_switch), "cannot get USB role switch\n");

	INIT_DELAYED_WORK(&status->refresh, s2mm005_refresh_typec);
	status->port = typec_register_port(dev, &cap);
	if (IS_ERR(status->port)) {
		usb_role_switch_put(status->role_switch);
		return dev_err_probe(dev, PTR_ERR(status->port), "cannot register Type-C port\n");
	}

	ret = devm_add_action_or_reset(dev, s2mm005_unregister_typec, status);
	if (ret)
		return ret;

	s2mm005_report_typec(status, state);
	s2mm005_sync_controller(status, state);
	queue_delayed_work(system_freezable_wq, &status->refresh,
			   round_jiffies_relative(2 * HZ));
	return 0;
}
#else
static int s2mm005_register_typec(struct i2c_client *client, u32 state)
{
	return 0;
}
#endif

static int s2mm005_status_probe(struct i2c_client *client)
{
	u32 state;
	int ret;

	if (!of_machine_is_compatible("samsung,dream2lteks") || client->addr != 0x33 ||
	    !i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	ret = s2mm005_read_state(client, S2MM005_FUNC_STATE, &state);
	if (ret)
		return dev_err_probe(&client->dev, ret, "cannot read Type-C firmware state\n");

	return s2mm005_register_typec(client, state);
}

static const struct of_device_id s2mm005_status_of_match[] = {
	{ .compatible = "samsung,sm-g955n-s2mm005-status" },
	{ }
};
MODULE_DEVICE_TABLE(of, s2mm005_status_of_match);

static struct i2c_driver s2mm005_status_driver = {
	.driver = {
		.name = "g955n-s2mm005-status",
		.of_match_table = s2mm005_status_of_match,
		.dev_groups = s2mm005_status_groups,
	},
	.probe = s2mm005_status_probe,
};
module_i2c_driver(s2mm005_status_driver);

MODULE_DESCRIPTION("SM-G955N S2MM005 Type-C status and DisplayPort link trial");
MODULE_LICENSE("GPL");
