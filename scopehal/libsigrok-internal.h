/*
 * This file is part of the libsigrok project.
 *
 * Copyright (C) 2013 Bert Vermeulen <bert@biot.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef LIBSIGROK_LIBSIGROK_INTERNAL_H
#define LIBSIGROK_LIBSIGROK_INTERNAL_H

#define HAVE_LIBUSB_1_0

#include "config.h"

#include <glib.h>
#ifdef HAVE_LIBUSB_1_0
#include <libusb.h>
#endif
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "libsigrok-proto.h"

#define SR_OK 0
#define SR_ERR -1
#define SR_ERR_ARG -2

struct zip;
struct zip_stat;

/**
 * @file
 *
 * libsigrok private header file, only to be used internally.
 */

/*--- Macros ----------------------------------------------------------------*/

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

#ifndef ARRAY_AND_SIZE
#define ARRAY_AND_SIZE(a) (a), ARRAY_SIZE(a)
#endif

#ifndef G_SOURCE_FUNC
#define G_SOURCE_FUNC(f) ((GSourceFunc) (void (*)(void)) (f)) /* Since 2.58. */
#endif

#define SR_RECEIVE_DATA_CALLBACK(f) \
	((sr_receive_data_callback) (void (*)(void)) (f))

/**
 * Read a 8 bits unsigned integer out of memory.
 * @param x a pointer to the input memory
 * @return the corresponding unsigned integer
 */
static inline uint8_t read_u8(const uint8_t *p)
{
	return p[0];
}
#define R8(x)	read_u8((const uint8_t *)(x))

/**
 * Read a 32 bits little endian unsigned integer out of memory.
 * @param x a pointer to the input memory
 * @return the corresponding unsigned integer
 */
static inline uint32_t read_u32le(const uint8_t *p)
{
	uint32_t u;

	u = 0;
	u <<= 8; u |= p[3];
	u <<= 8; u |= p[2];
	u <<= 8; u |= p[1];
	u <<= 8; u |= p[0];

	return u;
}
#define RL32(x) read_u32le((const uint8_t *)(x))

/**
 * Write a 8 bits unsigned integer to memory.
 * @param p a pointer to the output memory
 * @param x the input unsigned integer
 */
static inline void write_u8(uint8_t *p, uint8_t x)
{
	p[0] = x;
}
#define W8(p, x) write_u8((uint8_t *)(p), (uint8_t)(x))

/**
 * Write a 16 bits unsigned integer to memory stored as little endian.
 * @param p a pointer to the output memory
 * @param x the input unsigned integer
 */
static inline void write_u16le(uint8_t *p, uint16_t x)
{
	p[0] = x & 0xff; x >>= 8;
	p[1] = x & 0xff; x >>= 8;
}
#define WL16(p, x) write_u16le((uint8_t *)(p), (uint16_t)(x))

/**
 * Write a 32 bits unsigned integer to memory stored as little endian.
 * @param p a pointer to the output memory
 * @param x the input unsigned integer
 */
static inline void write_u32le(uint8_t *p, uint32_t x)
{
	p[0] = x & 0xff; x >>= 8;
	p[1] = x & 0xff; x >>= 8;
	p[2] = x & 0xff; x >>= 8;
	p[3] = x & 0xff; x >>= 8;
}
#define WL32(p, x) write_u32le((uint8_t *)(p), (uint32_t)(x))

/* Portability fixes for FreeBSD. */
#ifdef __FreeBSD__
#define LIBUSB_CLASS_APPLICATION 0xfe
#define libusb_has_capability(x) 0
#define libusb_handle_events_timeout_completed(ctx, tv, c) \
	libusb_handle_events_timeout(ctx, tv)
#endif

/*
 * Convenience for FTDI library version dependency.
 * - Version 1.5 introduced ftdi_tciflush(), ftdi_tcoflush(), and
 *   ftdi_tcioflush() all within the same commit, and deprecated
 *   ftdi_usb_purge_buffers() which suffered from inverse semantics.
 *   The API is drop-in compatible (arguments count and data types are
 *   identical). The libsigrok source code always flushes RX and TX at
 *   the same time, never individually.
 */
#if defined HAVE_FTDI_TCIOFLUSH && HAVE_FTDI_TCIOFLUSH
#  define PURGE_FTDI_BOTH ftdi_tcioflush
#else
#  define PURGE_FTDI_BOTH ftdi_usb_purge_buffers
#endif

/* Static definitions of structs ending with an all-zero entry are a
 * problem when compiling with -Wmissing-field-initializers: GCC
 * suppresses the warning only with { 0 }, clang wants { } */
#ifdef __clang__
#define ALL_ZERO { }
#else
#define ALL_ZERO { 0 }
#endif

#ifdef __APPLE__
#define SR_DRIVER_LIST_SECTION "__DATA,__sr_driver_list"
#else
#define SR_DRIVER_LIST_SECTION "__sr_driver_list"
#endif

#if !defined SR_DRIVER_LIST_NOREORDER && defined __has_attribute
#if __has_attribute(no_reorder)
#define SR_DRIVER_LIST_NOREORDER __attribute__((no_reorder))
#endif
#endif
#if !defined SR_DRIVER_LIST_NOREORDER
#define SR_DRIVER_LIST_NOREORDER /* EMPTY */
#endif

/**
 * Register a list of hardware drivers.
 *
 * This macro can be used to register multiple hardware drivers to the library.
 * This is useful when a driver supports multiple similar but slightly
 * different devices that require different sr_dev_driver struct definitions.
 *
 * For registering only a single driver see SR_REGISTER_DEV_DRIVER().
 *
 * Example:
 * @code{c}
 * #define MY_DRIVER(_name) \
 *     &(struct sr_dev_driver){ \
 *         .name = _name, \
 *         ...
 *     };
 *
 * SR_REGISTER_DEV_DRIVER_LIST(my_driver_infos,
 *     MY_DRIVER("driver 1"),
 *     MY_DRIVER("driver 2"),
 *     ...
 * );
 * @endcode
 *
 * @param name Name to use for the driver list identifier.
 * @param ... Comma separated list of pointers to sr_dev_driver structs.
 */
#define SR_REGISTER_DEV_DRIVER_LIST(name, ...) \
	static const struct sr_dev_driver *name[] \
		SR_DRIVER_LIST_NOREORDER \
		__attribute__((section (SR_DRIVER_LIST_SECTION), used, \
			aligned(sizeof(struct sr_dev_driver *)))) \
		= { \
			__VA_ARGS__ \
		};

/**
 * Register a hardware driver.
 *
 * This macro is used to register a hardware driver with the library. It has
 * to be used in order to make the driver accessible to applications using the
 * library.
 *
 * The macro invocation should be placed directly under the struct
 * sr_dev_driver definition.
 *
 * Example:
 * @code{c}
 * static struct sr_dev_driver driver_info = {
 *     .name = "driver",
 *     ....
 * };
 * SR_REGISTER_DEV_DRIVER(driver_info);
 * @endcode
 *
 * @param name Identifier name of sr_dev_driver struct to register.
 */
#define SR_REGISTER_DEV_DRIVER(name) \
	SR_REGISTER_DEV_DRIVER_LIST(name##_list, &name);

void sr_drivers_init(struct sr_context *context);

struct sr_context {
	struct sr_dev_driver **driver_list;
#ifdef HAVE_LIBUSB_1_0
	libusb_context *libusb_ctx;
#endif
	sr_resource_open_callback resource_open_cb;
	sr_resource_close_callback resource_close_cb;
	sr_resource_read_callback resource_read_cb;
	void *resource_cb_data;
};

struct sr_usbtmc_dev_inst {
	char *device;
	int fd;
};

/* Private driver context. */
struct drv_context {
	/** sigrok context */
	struct sr_context *sr_ctx;
	GSList *instances;
};

/*--- log.c -----------------------------------------------------------------*/

/* Provide a macro for other source code locations to re-use. */
#if defined(_WIN32) && (__GNUC__ > 4 || (__GNUC__ == 4 && __GNUC_MINOR__ >= 4))
/*
 * On MinGW, we need to specify the gnu_printf format flavor or GCC
 * will assume non-standard Microsoft printf syntax.
 */
#define ATTR_FMT_PRINTF(fmt_pos, arg_pos) \
		__attribute__((__format__ (__gnu_printf__, fmt_pos, arg_pos)))
#else
#define ATTR_FMT_PRINTF(fmt_pos, arg_pos)	G_GNUC_PRINTF(fmt_pos, arg_pos)
#endif

int sr_log(int loglevel, const char *format, ...) ATTR_FMT_PRINTF(2, 3);

/* Message logging helpers with subsystem-specific prefix string. */
#define sr_spew(...)	sr_log(SR_LOG_SPEW, LOG_PREFIX ": " __VA_ARGS__)
#define sr_dbg(...)	sr_log(SR_LOG_DBG,  LOG_PREFIX ": " __VA_ARGS__)
#define sr_info(...)	sr_log(SR_LOG_INFO, LOG_PREFIX ": " __VA_ARGS__)
#define sr_warn(...)	sr_log(SR_LOG_WARN, LOG_PREFIX ": " __VA_ARGS__)
#define sr_err(...)	sr_log(SR_LOG_ERR,  LOG_PREFIX ": " __VA_ARGS__)

/*--- device.c --------------------------------------------------------------*/

/** Scan options supported by a driver. */
#define SR_CONF_SCAN_OPTIONS 0x7FFF0000

/** Device options for a particular device. */
#define SR_CONF_DEVICE_OPTIONS 0x7FFF0001

/** Mask for separating config keys from capabilities. */
#define SR_CONF_MASK 0x1fffffff

/** Values for the changes argument of sr_dev_driver.config_channel_set. */
enum {
	/** The enabled state of the channel has been changed. */
	SR_CHANNEL_SET_ENABLED = 1 << 0,
};

struct sr_channel *sr_channel_new(struct sr_dev_inst *sdi,
		int index, int type, gboolean enabled, const char *name);
void sr_channel_free(struct sr_channel *ch);
void sr_channel_free_cb(void *p);
struct sr_channel *sr_next_enabled_channel(const struct sr_dev_inst *sdi,
		struct sr_channel *cur_channel);
gboolean sr_channels_differ(struct sr_channel *ch1, struct sr_channel *ch2);
gboolean sr_channel_lists_differ(GSList *l1, GSList *l2);

struct sr_channel_group *sr_channel_group_new(struct sr_dev_inst *sdi,
	const char *name, void *priv);
void sr_channel_group_free(struct sr_channel_group *cg);
void sr_channel_group_free_cb(void *cg);

/** Device instance data */
struct sr_dev_inst {
	/** Device driver. */
	struct sr_dev_driver *driver;
	/** Device instance status. SR_ST_NOT_FOUND, etc. */
	int status;
	/** Device instance type. SR_INST_USB, etc. */
	int inst_type;
	/** Device vendor. */
	char *vendor;
	/** Device model. */
	char *model;
	/** Device version. */
	char *version;
	/** Serial number. */
	char *serial_num;
	/** Connection string to uniquely identify devices. */
	char *connection_id;
	/** List of channels. */
	GSList *channels;
	/** List of sr_channel_group structs */
	GSList *channel_groups;
	/** Device instance connection data (used?) */
	void *conn;
	/** Device instance private data (used?) */
	void *priv;
	/** Session to which this device is currently assigned. */
	struct sr_session *session;
};

/* Generic device instances */
void sr_dev_inst_free(struct sr_dev_inst *sdi);

#ifdef HAVE_LIBUSB_1_0
/** USB device instance */
struct sr_usb_dev_inst {
	/** USB bus */
	uint8_t bus;
	/** Device address on USB bus */
	uint8_t address;
	/** libusb device handle */
	struct libusb_device_handle *devhdl;
};

/* USB-specific instances */
struct sr_usb_dev_inst *sr_usb_dev_inst_new(uint8_t bus,
		uint8_t address, struct libusb_device_handle *hdl);
void sr_usb_dev_inst_free(struct sr_usb_dev_inst *usb);
void sr_usb_dev_inst_free_cb(gpointer p); /* Glib wrapper. */
#endif

/* USBTMC-specific instances */
struct sr_usbtmc_dev_inst *sr_usbtmc_dev_inst_new(const char *device);
void sr_usbtmc_dev_inst_free(struct sr_usbtmc_dev_inst *usbtmc);

/*--- hwdriver.c ------------------------------------------------------------*/

const GVariantType *sr_variant_type_get(int datatype);
int sr_variant_type_check(uint32_t key, GVariant *data);
void sr_hw_cleanup_all(const struct sr_context *ctx);
struct sr_config *sr_config_new(uint32_t key, GVariant *data);
void sr_config_free(struct sr_config *src);
int sr_dev_acquisition_start(struct sr_dev_inst *sdi);
int sr_dev_acquisition_stop(struct sr_dev_inst *sdi);

/*--- session.c -------------------------------------------------------------*/

struct sr_session {
	/** Context this session exists in. */
	struct sr_context *ctx;
	/** List of struct sr_dev_inst pointers. */
	GSList *devs;
	/** List of struct sr_dev_inst pointers owned by this session. */
	GSList *owned_devs;
	/** List of struct datafeed_callback pointers. */
	GSList *datafeed_callbacks;
	GSList *transforms;
	struct sr_trigger *trigger;

	/** Callback to invoke on session stop. */
	sr_session_stopped_callback stopped_callback;
	/** User data to be passed to the session stop callback. */
	void *stopped_cb_data;

	/** Mutex protecting the main context pointer. */
	GMutex main_mutex;
	/** Context of the session main loop. */
	GMainContext *main_context;

	/** Registered event sources for this session. */
	GHashTable *event_sources;
	/** Session main loop. */
	GMainLoop *main_loop;
	/** ID of idle source for dispatching the session stop notification. */
	unsigned int stop_check_id;
	/** Whether the session has been started. */
	gboolean running;
};

int sr_session_source_add_internal(struct sr_session *session,
		void *key, GSource *source);
int sr_session_source_remove_internal(struct sr_session *session,
		void *key);
int sr_session_source_destroyed(struct sr_session *session,
		void *key, GSource *source);
int sr_session_fd_source_add(struct sr_session *session,
		void *key, gintptr fd, int events, int timeout,
		sr_receive_data_callback cb, void *cb_data);

int sr_session_source_add(struct sr_session *session, int fd,
		int events, int timeout, sr_receive_data_callback cb, void *cb_data);
int sr_session_source_add_pollfd(struct sr_session *session,
		GPollFD *pollfd, int timeout, sr_receive_data_callback cb,
		void *cb_data);
int sr_session_source_add_channel(struct sr_session *session,
		GIOChannel *channel, int events, int timeout,
		sr_receive_data_callback cb, void *cb_data);
int sr_session_source_remove(struct sr_session *session, int fd);
int sr_session_source_remove_pollfd(struct sr_session *session,
		GPollFD *pollfd);
int sr_session_source_remove_channel(struct sr_session *session,
		GIOChannel *channel);

int sr_session_send_meta(const struct sr_dev_inst *sdi,
		uint32_t key, GVariant *var);
int sr_session_send(const struct sr_dev_inst *sdi,
		const struct sr_datafeed_packet *packet);
int sr_sessionfile_check(const char *filename);
struct sr_dev_inst *sr_session_prepare_sdi(const char *filename,
		struct sr_session **session);

/*--- strutil.c -------------------------------------------------------------*/

int sr_atol(const char *str, long *ret);
int sr_atol_base(const char *str, long *ret, char **end, int base);
int sr_atoul_base(const char *str, unsigned long *ret, char **end, int base);
int sr_atoi(const char *str, int *ret);
int sr_atod(const char *str, double *ret);
int sr_atof(const char *str, float *ret);
int sr_atod_ascii(const char *str, double *ret);
int sr_atod_ascii_digits(const char *str, double *ret, int *digits);
int sr_atof_ascii(const char *str, float *ret);
int sr_atof_ascii_digits(const char *str, float *ret, int *digits);

int sr_count_digits(const char *str, int *digits);

GString *sr_hexdump_new(const uint8_t *data, const size_t len);
void sr_hexdump_free(GString *s);

/*--- usb.c -----------------------------------------------------------------*/

int sr_usb_split_conn(const char *conn,
	uint16_t *vid, uint16_t *pid, uint8_t *bus, uint8_t *addr);
#ifdef HAVE_LIBUSB_1_0
GSList *sr_usb_find(libusb_context *usb_ctx, const char *conn);
int sr_usb_open(libusb_context *usb_ctx, struct sr_usb_dev_inst *usb);
void sr_usb_close(struct sr_usb_dev_inst *usb);
int usb_source_add(struct sr_session *session, struct sr_context *ctx,
		int timeout, sr_receive_data_callback cb, void *cb_data);
int usb_source_remove(struct sr_session *session, struct sr_context *ctx);
int usb_get_port_path(libusb_device *dev, char *path, int path_len);
gboolean usb_match_manuf_prod(libusb_device *dev,
		const char *manufacturer, const char *product);
#endif

#endif
