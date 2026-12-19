#include <zephyr/kernel.h>

#if defined(CONFIG_SENSOR_BNO085)

#include <string.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>

#include "BNO085.h"
#include "sh2.h"
#include "sh2_SensorValue.h"

LOG_MODULE_REGISTER(bno085, LOG_LEVEL_INF);

static const struct i2c_dt_spec bus = I2C_DT_SPEC_GET(DT_NODELABEL(bno085));
static const struct gpio_dt_spec int_pin =
	GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), bno_int_gpios);
static const sh2_SensorConfig_t report_config = {.reportInterval_us = 10000};
static bool opened;
static bool reset;
static bool received;
static bool quat_ready;
static float orientation[4];
static float acceleration[3];

static int hal_open(sh2_Hal_t *hal)
{
	static const uint8_t reset_packet[] = {5, 0, 1, 0, 1};

	for (int attempt = 0; attempt < 5; attempt++)
	{
		if (!i2c_write_dt(&bus, reset_packet, sizeof(reset_packet)))
		{
			k_msleep(300);
			return 0;
		}
		k_msleep(30);
	}
	return -EIO;
}

static void hal_close(sh2_Hal_t *hal)
{
}

static uint32_t hal_time(sh2_Hal_t *hal)
{
	return (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
}

static int hal_read(sh2_Hal_t *hal, uint8_t *data, unsigned int capacity, uint32_t *time)
{
	uint8_t header[4];
	received = false;
	*time = hal_time(hal);
	if (gpio_pin_get_dt(&int_pin) != 1 || i2c_read_dt(&bus, header, sizeof(header)))
		return 0;

	/* BNO085 repeats the SHTP header when the full packet is read. */
	uint16_t length = sys_get_le16(header) & 0x7fff;
	if (length <= sizeof(header) || length > capacity)
		return 0;
	if (i2c_read_dt(&bus, data, length))
		return 0;

	received = true;
	return length;
}

static int hal_write(sh2_Hal_t *hal, uint8_t *data, unsigned int length)
{
	int err = i2c_write_dt(&bus, data, length);
	return err ? err : (int)length;
}

static sh2_Hal_t hal = {
	.open = hal_open,
	.close = hal_close,
	.read = hal_read,
	.write = hal_write,
	.getTimeUs = hal_time,
};

static void event_callback(void *cookie, sh2_AsyncEvent_t *event)
{
	if (event->eventId == SH2_RESET)
		reset = true;
}

static void sensor_callback(void *cookie, sh2_SensorEvent_t *event)
{
	sh2_SensorValue_t value;

	if (sh2_decodeSensorEvent(&value, event))
		return;
	if (value.sensorId == SH2_ARVR_STABILIZED_GRV)
	{
		const sh2_RotationVector_t *rv = &value.un.arvrStabilizedGRV;
		orientation[0] = rv->real;
		orientation[1] = rv->i;
		orientation[2] = rv->j;
		orientation[3] = rv->k;
		quat_ready = true;
	}
	else if (value.sensorId == SH2_LINEAR_ACCELERATION)
	{
		acceleration[0] = value.un.linearAcceleration.x;
		acceleration[1] = value.un.linearAcceleration.y;
		acceleration[2] = value.un.linearAcceleration.z;
	}
}

static int configure_reports(void)
{
	int err = sh2_setSensorConfig(SH2_ARVR_STABILIZED_GRV, &report_config);
	if (!err)
		err = sh2_setSensorConfig(SH2_LINEAR_ACCELERATION, &report_config);
	return err;
}

int bno085_init(void)
{
	if (!i2c_is_ready_dt(&bus) || !gpio_is_ready_dt(&int_pin))
		return -ENODEV;
	int err = gpio_pin_configure_dt(&int_pin, GPIO_INPUT);
	if (err)
		return err;
	if (opened)
		sh2_close();
	opened = false;
	reset = false;
	quat_ready = false;
	memset(acceleration, 0, sizeof(acceleration));

	err = sh2_open(&hal, event_callback, NULL);
	if (err)
		return err;
	opened = true;

	sh2_ProductIds_t ids;
	err = sh2_getProdIds(&ids);
	if (!err)
		err = sh2_setSensorCallback(sensor_callback, NULL);
	if (!err)
	{
		reset = false;
		err = configure_reports();
	}
	if (err)
	{
		sh2_close();
		opened = false;
	}
	else
	{
		LOG_INF("BNO085 ready at 0x%02x, reports at 100 Hz", bus.addr);
	}
	return err;
}

void bno085_shutdown(void)
{
	if (opened)
	{
		sh2_devSleep();
		sh2_close();
		opened = false;
	}
}

bool bno085_read(float quat[4], float accel[3])
{
	for (int packet = 0; packet < 8; packet++)
	{
		sh2_service();
		if (!received || reset)
			break;
	}

	if (reset)
	{
		quat_ready = false;
		memset(acceleration, 0, sizeof(acceleration));
		reset = false;
		if (configure_reports())
			reset = true;
		return false;
	}
	if (!quat_ready)
		return false;

	memcpy(quat, orientation, sizeof(orientation));
	memcpy(accel, acceleration, sizeof(acceleration));
	quat_ready = false;
	return true;
}

#endif
