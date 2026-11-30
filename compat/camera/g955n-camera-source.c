// SPDX-License-Identifier: GPL-2.0-or-later
/* Publish color frames from the SM-G955N raw cameras on demand. */
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>
#include <linux/videodev2.h>
#include <pipewire/pipewire.h>
#include <signal.h>
#include <spa/param/video/format-utils.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define OUTPUT_WIDTH 640
#define OUTPUT_FPS 8

struct camera {
	struct pw_main_loop *loop;
	struct spa_source *timer;
	struct pw_stream *stream;
	GstElement *pipeline;
	GstElement *source;
	const char *bus_info;
	GstAppSink *sink;
	GstBus *bus;
	GstSample *sample;
	unsigned int height;
	bool failed;
};

static void process(void *data)
{
	struct camera *camera = data;
	struct pw_buffer *buffer;
	struct spa_data *plane;
	GstVideoInfo info;
	GstVideoFrame frame;
	unsigned int stride = OUTPUT_WIDTH * 2;
	unsigned int size = stride * camera->height;

	if (!camera->sample)
		return;
	buffer = pw_stream_dequeue_buffer(camera->stream);
	if (!buffer)
		return;

	if (buffer->buffer->n_datas != 1 || !buffer->buffer->datas[0].chunk) {
		pw_stream_queue_buffer(camera->stream, buffer);
		pw_stream_set_error(camera->stream, -EINVAL, "Unsupported camera buffer layout");
		return;
	}
	plane = &buffer->buffer->datas[0];
	plane->chunk->offset = 0;
	plane->chunk->size = 0;
	plane->chunk->stride = stride;
	if (plane->data && plane->maxsize >= size &&
	    gst_video_info_from_caps(&info, gst_sample_get_caps(camera->sample)) &&
	    GST_VIDEO_INFO_FORMAT(&info) == GST_VIDEO_FORMAT_YUY2 &&
	    GST_VIDEO_INFO_WIDTH(&info) == OUTPUT_WIDTH &&
	    GST_VIDEO_INFO_HEIGHT(&info) == (int)camera->height &&
	    gst_video_frame_map(&frame, &info, gst_sample_get_buffer(camera->sample), GST_MAP_READ)) {
		const uint8_t *source = GST_VIDEO_FRAME_PLANE_DATA(&frame, 0);
		int source_stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);

		if (source_stride >= (int)stride) {
			for (unsigned int row = 0; row < camera->height; row++)
				memcpy((uint8_t *)plane->data + row * stride,
				       source + row * source_stride, stride);
			plane->chunk->size = size;
		}
		gst_video_frame_unmap(&frame);
	}
	g_clear_pointer(&camera->sample, gst_sample_unref);
	pw_stream_queue_buffer(camera->stream, buffer);
}

static void tick(void *data, uint64_t expirations)
{
	struct camera *camera = data;
	GstMessage *message;
	GstSample *sample;

	(void)expirations;
	message = gst_bus_pop_filtered(camera->bus, GST_MESSAGE_ERROR | GST_MESSAGE_EOS);
	if (message) {
		if (GST_MESSAGE_TYPE(message) == GST_MESSAGE_ERROR) {
			GError *error = NULL;

			gst_message_parse_error(message, &error, NULL);
			fprintf(stderr, "Camera capture failed: %s\n", error->message);
			g_error_free(error);
		}
		gst_message_unref(message);
		pw_stream_set_error(camera->stream, -EIO, "Camera capture ended");
		return;
	}

	sample = gst_app_sink_try_pull_sample(camera->sink, 0);
	if (sample) {
		g_clear_pointer(&camera->sample, gst_sample_unref);
		camera->sample = sample;
	}
	if (camera->sample && pw_stream_is_driving(camera->stream))
		pw_stream_trigger_process(camera->stream);
}

static gchar *find_capture_device(const char *bus_info)
{
	glob_t paths = {};
	gchar *device = NULL;

	if (!glob("/dev/video[0-9]*", 0, NULL, &paths)) {
		for (size_t i = 0; i < paths.gl_pathc; i++) {
			struct v4l2_capability cap = {};
			uint32_t caps;
			int fd, ret;

			fd = open(paths.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
			if (fd < 0)
				continue;
			do {
				ret = ioctl(fd, VIDIOC_QUERYCAP, &cap);
			} while (ret == -1 && errno == EINTR);
			close(fd);
			if (ret || strncmp((const char *)cap.bus_info, bus_info,
					   sizeof(cap.bus_info)))
				continue;
			caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ?
				cap.device_caps : cap.capabilities;
			if ((caps & (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING)) ==
			    (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING)) {
				device = g_strdup(paths.gl_pathv[i]);
				break;
			}
		}
	}
	globfree(&paths);
	return device;
}

static void stream_state(void *data, enum pw_stream_state old,
			 enum pw_stream_state state, const char *error)
{
	struct camera *camera = data;
	struct pw_loop *loop = pw_main_loop_get_loop(camera->loop);
	struct timespec interval = { .tv_nsec = SPA_NSEC_PER_SEC / OUTPUT_FPS };

	if (old == PW_STREAM_STATE_STREAMING) {
		pw_loop_update_timer(loop, camera->timer, NULL, NULL, false);
		gst_element_set_state(camera->pipeline, GST_STATE_NULL);
		g_clear_pointer(&camera->sample, gst_sample_unref);
	}
	if (state == PW_STREAM_STATE_STREAMING) {
		g_autofree gchar *device = find_capture_device(camera->bus_info);

		if (!device) {
			pw_stream_set_error(camera->stream, -ENODEV,
					    "No streaming camera on %s", camera->bus_info);
			return;
		}
		g_object_set(camera->source, "device", device, NULL);
		if (gst_element_set_state(camera->pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
			pw_stream_set_error(camera->stream, -EIO, "Camera capture could not start");
			return;
		}
		pw_loop_update_timer(loop, camera->timer, &interval, &interval, false);
	} else if (state == PW_STREAM_STATE_ERROR || state == PW_STREAM_STATE_UNCONNECTED) {
		if (error)
			fprintf(stderr, "Camera PipeWire stream: %s\n", error);
		camera->failed = true;
		pw_main_loop_quit(camera->loop);
	}
}

static void format_changed(void *data, uint32_t id, const struct spa_pod *format)
{
	struct camera *camera = data;
	struct spa_video_info_raw info = {};
	uint8_t memory[256];
	struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(memory, sizeof(memory));
	const struct spa_pod *buffers;

	if (id != SPA_PARAM_Format || !format)
		return;
	if (spa_format_video_raw_parse(format, &info) < 0 ||
	    info.format != SPA_VIDEO_FORMAT_YUY2 ||
	    info.size.width != OUTPUT_WIDTH || info.size.height != camera->height) {
		pw_stream_set_error(camera->stream, -EINVAL, "Unsupported camera format");
		return;
	}
	buffers = spa_pod_builder_add_object(&builder, SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers,
		SPA_PARAM_BUFFERS_buffers, SPA_POD_CHOICE_RANGE_Int(4, 2, 8),
		SPA_PARAM_BUFFERS_blocks, SPA_POD_Int(1),
		SPA_PARAM_BUFFERS_size, SPA_POD_Int(OUTPUT_WIDTH * camera->height * 2),
		SPA_PARAM_BUFFERS_stride, SPA_POD_Int(OUTPUT_WIDTH * 2),
		SPA_PARAM_BUFFERS_dataType, SPA_POD_CHOICE_FLAGS_Int(
			(1 << SPA_DATA_MemPtr) | (1 << SPA_DATA_MemFd)));
	pw_stream_update_params(camera->stream, &buffers, 1);
}

static const struct pw_stream_events events = {
	PW_VERSION_STREAM_EVENTS,
	.state_changed = stream_state,
	.param_changed = format_changed,
	.process = process,
};

static void stop_loop(void *data, int signal)
{
	struct camera *camera = data;

	(void)signal;
	pw_main_loop_quit(camera->loop);
}

int main(int argc, char **argv)
{
	struct camera camera = {};
	struct pw_loop *loop;
	const char *description, *name;
	int width, height, status = EXIT_FAILURE;
	GError *error = NULL;
	gchar *pipeline;
	uint8_t memory[256];
	struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(memory, sizeof(memory));
	const struct spa_pod *format;

	if (argc != 2 || (strcmp(argv[1], "front") && strcmp(argv[1], "rear"))) {
		fprintf(stderr, "Usage: %s front|rear\n", argv[0]);
		return EXIT_FAILURE;
	}
	if (!strcmp(argv[1], "front")) {
		name = "g955n.camera.front";
		description = "SM-G955N Front Camera";
		camera.bus_info = "platform:12cb0000.csis";
		width = 1632;
		height = 918;
		camera.height = 360;
	} else {
		name = "g955n.camera.rear";
		description = "SM-G955N Rear Camera";
		camera.bus_info = "platform:12ca0000.csis";
		width = 2016;
		height = 1512;
		camera.height = 480;
	}

	gst_init(NULL, NULL);
	pw_init(NULL, NULL);
	pipeline = g_strdup_printf(
		"v4l2src name=capture io-mode=mmap ! video/x-bayer,format=bggr10le,width=%d,height=%d "
		"! bayer2rgb ! videoscale ! videoconvert ! video/x-raw,format=YUY2,width=%u,height=%u "
		"! appsink name=frames max-buffers=1 drop=true sync=false wait-on-eos=false",
		width, height, OUTPUT_WIDTH, camera.height);
	camera.pipeline = gst_parse_launch(pipeline, &error);
	g_free(pipeline);
	if (error) {
		fprintf(stderr, "Camera pipeline: %s\n", error->message);
		g_error_free(error);
		goto cleanup;
	}
	camera.source = gst_bin_get_by_name(GST_BIN(camera.pipeline), "capture");
	camera.sink = GST_APP_SINK(gst_bin_get_by_name(GST_BIN(camera.pipeline), "frames"));
	camera.bus = gst_element_get_bus(camera.pipeline);

	camera.loop = pw_main_loop_new(NULL);
	if (!camera.loop)
		goto cleanup;
	loop = pw_main_loop_get_loop(camera.loop);
	camera.timer = pw_loop_add_timer(loop, tick, &camera);
	if (!camera.timer)
		goto cleanup;
	pw_loop_add_signal(loop, SIGINT, stop_loop, &camera);
	pw_loop_add_signal(loop, SIGTERM, stop_loop, &camera);
	camera.stream = pw_stream_new_simple(loop, description,
		pw_properties_new(PW_KEY_MEDIA_CLASS, "Video/Source",
				  PW_KEY_MEDIA_ROLE, "Camera",
				  PW_KEY_MEDIA_TYPE, "Video",
				  PW_KEY_MEDIA_CATEGORY, "Capture",
				  PW_KEY_NODE_NAME, name,
				  PW_KEY_NODE_DESCRIPTION, description,
				  NULL),
		&events, &camera);
	if (!camera.stream)
		goto cleanup;

	format = spa_format_video_raw_build(&builder, SPA_PARAM_EnumFormat,
		&SPA_VIDEO_INFO_RAW_INIT(.format = SPA_VIDEO_FORMAT_YUY2,
			.size = SPA_RECTANGLE(OUTPUT_WIDTH, camera.height),
			.framerate = SPA_FRACTION(OUTPUT_FPS, 1)));
	if (pw_stream_connect(camera.stream, PW_DIRECTION_OUTPUT, PW_ID_ANY,
			      PW_STREAM_FLAG_DRIVER | PW_STREAM_FLAG_MAP_BUFFERS, &format, 1) < 0)
		goto cleanup;
	if (pw_main_loop_run(camera.loop) == 0 && !camera.failed)
		status = EXIT_SUCCESS;

cleanup:
	if (camera.stream)
		pw_stream_destroy(camera.stream);
	if (camera.loop)
		pw_main_loop_destroy(camera.loop);
	if (camera.pipeline) {
		gst_element_set_state(camera.pipeline, GST_STATE_NULL);
		gst_object_unref(camera.pipeline);
	}
	if (camera.source)
		gst_object_unref(camera.source);
	if (camera.bus)
		gst_object_unref(camera.bus);
	if (camera.sink)
		gst_object_unref(camera.sink);
	g_clear_pointer(&camera.sample, gst_sample_unref);
	pw_deinit();
	return status;
}
