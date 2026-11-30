# SM-G955N camera and flash board bring-up

The Samsung Korean revision 10 board connects the S2MPB02 camera and flash
power IC to USI10 HSI2C25 at address 0x59. Its NFC and optical sensors share
the other USI10 channel, HSI2C26. Samsung selects both channels in the USI
system register. The mainline DTS fragment `compat/nfc/g955n-usi10.dtsi`
selects the corresponding dual I²C mode and enables both child controllers.

Build the optional `g955n-s2mpb02-readback` module against the running
SM-G955N kernel and load it once for diagnosis. It claims the address
only during the reads and releases it before module initialization returns.
It does not scan other addresses, register a persistent client, enable an
emitter, or change regulator settings. On the handset, the boost
configuration byte 0x90 matched Samsung's revision 1 detection. Reboot
removes the diagnostic module on kernels built without module unloading.

The result confirms communication with the shared power and flash IC.
Camera regulator control, sensor identification, flash output and V4L2
capture are separate checks.

## White torch

Include `g955n-s2mpb02-torch.dtsi` with the dual-channel USI10 fragment
and install `g955n-s2mpb02-torch` for the exact kernel release. Linux
exports `/sys/class/leds/white:torch/brightness` with levels 0 through 3.
The enabled range follows Samsung's ordinary 20, 40 and 60 mA table
entries. The driver reads the enable pin and programmed current to
report brightness. It keeps the high-current flash trigger inactive
and leaves the second illuminator and camera rails untouched.

Boot, shutdown and standby use the kernel LED class. An off request
drops the physical enable and restores the original torch current
selector. Suspend powers the output down and resume restores the
prior level.

## Camera module identification

Include `g955n-camera-rom-id.dtsi` after the torch fragment and install
`g955n-camera-rom-id` for the same kernel. The torch driver provides the
two camera ROM supplies through the regulator framework. It checks both
voltage selectors before registration. The read-only model attributes
are available to root on the I²C and SPI camera ROM devices.

The front device uses USI11 HSI2C28 at address 0x51 and S2MPB02 LDO6.
The rear device uses camera SPI0, with GPC3-1 as active-low chip select,
and S2MPB02 LDO17. Each read enables only the ROM supply it requires,
reads the first five bytes of the stock module header, and disables the
supply. The attributes publish just the model name. The observed front
module is S5K3H1 and the rear module is S5K2L2.

The ROM path supplies the camera module information for this unit. The
sensor clock, power and reset sequence for streaming, CSI receiver and
V4L2 capture path still need their own bring-up.

## Front imaging sensor

Include `g955n-s5k3h1-readback.dtsi` after the camera ROM fragment.
The added driver controls the front sensor on USI11 HSI2C27 at 0x35.
The front EEPROM remains on HSI2C28. The front sensor takes its stock
four rails from the S2MPB02 and a 26 MHz CIS_CLK1 on GPK0-1. GPC0-3
is the active-low reset. The regulator provider applies and verifies the board selector on a
disabled rail at registration and before enabling it. It refuses to
alter a rail already enabled at a different voltage.

The root-only `sensor_registers` attribute checks the powered sensor
model, revision and standby state. Writing `1` to root-only
`stream_probe` applies the stock 1632×918 at 30 fps mode, watches the
sensor frame counter advance and checks the return to standby.
Both operations assert reset, idle the clock pin and drop the power
rails at the end. The probe generates and discards the sensor stream.
A separate CSI receiver and media pipeline are needed to capture pixels
in V4L2.

## Front CSI link check

The checked capture path starts at CSIS1 0x12cb0000. The handset reports
receiver register version 0x03070000. The tested stock front mode
uses two lanes, RAW10, 1632×918 and settle code 7. For the test the
camera bus is raised from its 33.3125 MHz boot rate to 133.25 MHz.
The lower rate produced a CSIS receive overflow before the change.

Build `g955n-csis1-link-test` for the live kernel. The bounded probe
logs when CSIS1 is armed. Start the front driver's `stream_probe` from
a second root process during the reception window. The module checks
frame start and end, the receiver counter, receiver errors, and that
all four DMA channels stay inactive. It restores the receiver, the shared
PHY controls and camera clock immediately afterward. A successful test
reports its result through the kernel log and returns EAGAIN from
module initialization so the one-shot can be repeated without reboot.

`config/mainline618-camera-media.fragment` enables the standard V4L2
and media-controller core for a separate kernel build. The reception
test uses the existing handset kernel and allocates no capture buffers.

## CAM0 frame buffer mapping

The board routes CSIS1 DMA through the normal-world CAM0 System MMU
at 0x12d10000. The handset reports System MMU version 7.0. CAM0 uses
the standard Exynos IOMMU driver plus its board clock gate. The
camera and ABOX attach to separate IOMMU groups.

The CAM0 diagnostic fragment and its two modules check a translated
4 MiB, 32-bit DMA aperture. The test matches all 1024 page translations
against the allocated buffer and verifies that the mapping is removed
when it finishes. The 32-bit end check permits an inclusive last byte
of 0xffffffff. The test performs no camera DMA and records no pixels.

### Stock CSIS1 DMA reference

The 8895 CSIS receiver registers and the CSISx4 DMA common registers
are separate blocks. Samsung's clock tables assign the common DMA
ACLK, asynchronous master and peripheral gates to CAM CMU offsets
0x2078, 0x2038 and 0x2118. The Samsung sensor clock setup includes
both the CSISx4 DMA Q-channel at 0x3028 and its QoS Q-channel at
0x3038. The stock gate logic distinguishes the manual gate value
from the automatic clock-gating bit. The common DMA register window
starts at 0x12ce0000. A gate snapshot alone does not establish that
the common block is accessible.

`clock_status=1` reports the three CSIS1 gates. `clock_register=` selects
one additional, allowlisted CAM CMU register and logs immediately before
and after that read. Both modes hold the camera bus at the same enabled
rate as the link test, then restore the initial rate. Neither accesses
the receiver or runs DMA. They return EAGAIN after a completed snapshot.
Read-only snapshots without the bus hold interrupted handset response.
The bus-held sequence completed on the handset and restored the boot
clock rate after each read.

`dma_common_status=1` reads the shared DMA control while holding the
same bus rate and checking the mux, three gates and both Q-channels.
`dma_common_setup=1` additionally applies Samsung's arbitration,
processing, SRAM split and matrix settings with the receiver idle,
then verifies and restores all four registers. Both modes return
EAGAIN after success. The test leaves the per-channel DMA disabled.

The front sensor's 1632×918 mode uses legacy 2D RAW10 storage and
the parallel DMA input. The extent depends on the PACK12 flag.
With it set, the handset wrote 922 rows at 2448 bytes per row.
With it clear, it wrote 922 rows at 3264 bytes per row, with
right-aligned 10-bit samples in little-endian 16-bit words.
The sensor reports 918 active image rows. The first four DMA rows
carry non-image data. Keep all 922 rows in the scratch buffer and
skip the first four when returning the active image to V4L2 users.

`capture=1` runs a bounded VC0 test using the stock common setup
and the translated CAM0 DMA device. It holds a runtime PM reference
on the System MMU until DMA has stopped and the buffer is unmapped.
Use `raw10_pack12=1` to test the alternate packed storage mode.
Start the sensor's short `stream_probe`
after `VC0 waiting for first CSI frame with DMA disabled`. The test
checks two DMA completion events, disables VC0 and waits for the
abort acknowledgement before examining the buffer. It verifies that
each of the 922 rows changed and that the memory beyond the expected
frame remains intact. Pixel data is discarded in the kernel. If DMA
stop cannot be confirmed, the test retains the mapping and the runtime
PM reference and holds CSIS1 in reset until reboot.

## V4L2 front sensor subdevice

Keep the same front sensor fragment and build the module against the
kernel using `config/mainline618-camera-media.fragment`. The driver
checks the chip ID and CSI-2 endpoint, then registers one V4L2 source
pad for 1632×918 SBGGR10 at 30 fps. The media receiver can query the
two D-PHY lanes and start and stop the stream with the existing sensor
power sequence. Root-only readback shares the stream lock, so a
diagnostic cannot reset an active stream. Suspend is rejected while
the sensor is streaming until the receiver owns suspend and restart.

On kernels without the media core, the module retains the readback
interface. The endpoint is ready for a receiver link and a capture
queue later. The subdevice alone provides no application capture node.

## V4L2 front-camera capture

Apply `g955n-csis1-video.dtsi` over the board tree with the S5K3H1
sensor and CAM0 provider. It links the receiver to the sensor and
disables the old buffer-only CAM0 consumer. Build both drivers with
the media-enabled kernel. After loading the matching S5K3H1 module,
load `g955n-csis1-link-test` with `video=1`.

Install the matching `mc`, `videodev`, `v4l2-async` and `v4l2-fwnode`
modules alongside the camera modules and run `depmod`. Keep the
media-enabled S5K3H1 module as the sole installed copy of that module.
Install and enable `g955n-csis1-video.service` to load the sensor and
receiver on boots with the CSIS1 endpoint. The native readback module
can be restored from its backup when rolling back the camera trial.

Apply kernel patch `0015-media-g955n-csis1-videobuf2.patch` with the
camera media fragment to select the videobuf2 modules. With those
dependencies, the video node supports standard MMAP streaming and
`read()` at 1632×918 in little-endian BG10. A CAM0 scratch buffer
receives each frame before copying it into the queued V4L2 buffer.
The sensor stays powered while frames are queued. The driver stops
DMA before accessing the scratch buffer and releases camera resources
when the queue stops or runs dry.

Kernels built with the media core alone retain single-frame `read()`.
Higher-rate streaming remains open.

## Front-camera Wayland preview

On Ubuntu 24.04, install `gstreamer1.0-tools`,
`gstreamer1.0-plugins-base`, `gstreamer1.0-plugins-good` and
`gstreamer1.0-plugins-bad` from Ubuntu's package archive. Install
`g955n-camera-preview` into `/usr/local/bin/` and its desktop file
into `/usr/local/share/applications/`. Open **Front Camera** from
the logged-in GNOME Wayland session. The launcher finds the capture
node by its V4L2 name so it works if another camera changes the
device number. It debayers the raw frames for display and saves no
photos or video.

For camera power failures, enable the front module's root-only
`trace_power` parameter and run the existing `sensor_registers` check.
The trace records the supply, clock, reset and I²C steps and the
power-down result. With the retained console DT fragment installed,
include informational messages in the kernel console level during the
test so the operation preceding a hang can be recovered after reset.

## Rear camera bring-up

The S5K2L2 ROM identification is verified. The stock Korean board
tree puts the imaging sensor at 7-bit address 0x2d on HSI2C1
(at 0x10990000, GPC2-0/1) and uses the MCLK0 function on
GPK0-0 and an active-low reset on GPC0-4. The 73C3 companion
shares the bus at 0x3d and has its own GPC1-1 reset, SPI1
interface and MCLK2 pinmux. The normal Samsung power sequence
uses separate companion, sensor, autofocus and OIS supplies. The
ROM's limited regulator sequence cannot power the imaging path.
Samsung routes the rear sensor through CSIS0 at 0x12ca0000. Its
stock S5K2L2 modes use four data lanes, including the 2016×1512
30 fps mode. The retained device tree has HSI2C1 disabled.
A BOOT trial that enabled it at the stock 400 kHz reached
the Ubuntu root filesystem and then hit a DECON page-table-walk
fault during display handoff. The previous BOOT has been restored.
A follow-up read-only initramfs trial with DECON disabled
registered HSI2C1. Its sensor and companion remain unpowered.

For the rear control path, the optional
`g955n-rear-camera-state` module reads the PERIC1 clock gate,
Q-channel and current S2MPB02 supply controls. It does not access
the rear I²C controller or sensor and exits with `ECANCELED` after
printing the snapshot. A read-only initramfs trial can report the
adapter through the `rear-i2c` USB diagnostic command. Include
`g955n-rear-camera-i2c.dtsi` in a board tree with the HSI2C1 node.
For this trial enable USB diagnostics and recovery return, keep
the root read-only, and disable DECON handoff.

The opt-in `g955n-s5k2l2-readback.dtsi` adds the cold-probe
regulators, reset GPIOs and two 26 MHz clocks to that trial.
Include `regmap-i2c`, `g955n-s2mpb02-torch` and
`g955n-s5k2l2-readback` in the initramfs and enable
`g955n.rear_camera_id=1` in the read-only trial. The optional
`g955n-rear-camera-state` module records the supply controls
after the probe. The driver reads model and revision registers
without installing a mode or starting any stream. It uses the
stock 0.8 V C3 companion default and the stock cold-start
sequence. Companion voltage binning is outside this ID test.

For the optional sensor-only stream trial, generate
`s5k2l2-setfile.generated.h` with `scripts/build_s5k2l2_setfile.py`
using Samsung's `fimc-is-cis-2l2-setB.h`. Build the sensor module
with `KCFLAGS=-DG955N_S5K2L2_SETFILE` and add
`g955n.rear_camera_stream=1` to the cold-ID initramfs trial.
The test loads the stock global and 2016×1512 mode, verifies
that the sensor's frame counter advances, then checks standby
before shutting down the rails. Apply proposal 0151 to the
6.18 kernel to use the 16-byte FIFO selected by the rear I²C
fragment. The wider FIFO setting timed out on the first
1,186-byte setfile burst. CSIS0 reception and DMA are outside
this sensor-only check.

The separate CSIS0 link trial uses
`g955n-csis1-link-test` built with `KCFLAGS=-DG955N_CSIS_LINK_ONLY`.
Add `samsung,g955n-rear-link-probe` under the trial DT's
`/chosen` and boot with `g955n.rear_camera_link=1` in addition
to the read-only stream trial flags. The initramfs waits for
CSIS0 to arm before it starts the sensor. The receiver trial
disables all VC DMA, observes VC0 frame boundaries and restores
its saved registers before recovery. The link uses Samsung's
VC-and-data-type interleave mode and records the PHY stop-state
bits throughout the test.

Add `g955n.rear_camera_companion=1` to read the 73C3 ID and stream
control before starting the sensor. Include `g955n-camera-rom-id` and `spi-s3c64xx` if the controller
is modular, then add `g955n.rear_camera_companion_rom=1` to check the Dream2
rear ROM header and the C3 firmware CRC for the S5K3H1 pairing.
The ROM check runs after the sensor rails shut down. It reads
the flash through SPI0 and reports the validated range.

Include `g955n-c3-spi-readback.dtsi` in the isolated cold probe
to add the companion SPI1 endpoint. The existing companion
readback flag then checks the chip ID on SPI1 after I²C readback
and before releasing the rails. SPI1 uses the stock GPC3-5 chip
select and 8 MHz. Proposal 0152 gives this controller the existing
bounded short-PIO wait while preserving its register layout and divider.

For the SRAM test, build the rear module with
`KCFLAGS=-DG955N_C3_SRAM`, include `firmware_class` if the loader is
modular, and put the verified stock `companion_fw_2l2_3h1.bin` in
`/lib/firmware/samsung/` within the private initramfs. Use
`g955n.rear_camera_companion=1` and
`g955n.rear_camera_companion_fw=1` with the read-only cold probe.
Leave the sensor stream and receiver link flags off. The test
uploads to volatile SRAM and compares the chip's checksum with
the firmware trailer before powering down. Adding
`g955n.rear_camera_companion_start=1` also requests the stock
ARM start sequence after a matching SRAM checksum. The
diagnostic looks for a firmware signature on SPI1 and
confirms that the stream is still disabled over control I²C.

The combined link trial adds `g955n.rear_camera_link=1` and
`g955n.rear_camera_companion_link=1` to the ARM start test.
Build the rear module with both `G955N_C3_SRAM` and
`G955N_S5K2L2_SETFILE`. The CSIS0 observer stays armed while
the firmware loads. The trial uses Samsung's no-M2M-calibration
branch and rear mode 7, starts the companion before the
sensor, and stops both before dropping the rails. It checks
packet reception, with DMA disabled for all virtual channels.
On the tested phone `g955n.rear_camera_double_cam_bus=1`
selects 266.5 MHz for the reception window. Six consecutive
frames were received without receiver errors at this setting.

For a rear buffer mapping check, select the sole CAM0 buffer-test
DT consumer and disable the front CSIS consumer. Include
`g955n-cam0-clock` and `g955n-csis1-buffer-test`, and boot the
read-only ID trial with `g955n.rear_camera_buffer=1`. CAM0 maps
8 MiB as one contiguous IOVA and checks every backing page.
This check powers neither sensor.

The opt-in `g955n.rear_camera_capture=1` trial uses the same
single-owner DT and also needs the full combined companion
link configuration. It holds CAM0 active, maps the 8 MiB
buffer, and only enables VC0 DMA after a complete CSI frame.
The kernel checks DMA completion, stop acknowledgement and
RAW10 buffer bounds before releasing the mapping. Reboot to
recovery is required if DMA stop cannot be proved.

Cross-check those board assignments against the Samsung
`exynos8895-dream2lte_common.dtsi` and
`fimc-is-device-module-2l2.c` before enabling sensor power.
Keep a single CAM0 IOMMU owner. Boot testing previously identified
a kernel fault when two separate camera consumers claimed that
System MMU. Rear sensor identification and frame generation
and CSIS0 packet reception have passed. Pixel capture and
autofocus remain open.

### Rear V4L2 capture

For a rear-only topology, include `g955n-csis0-video.dtsi` with the
rear I²C, torch regulator, and C3 SPI fragments. The fragment disables
CSIS1 and the buffer-test node and assigns CAM0 to CSIS0.
Build the sensor module with `G955N_C3_SRAM` and `G955N_S5K2L2_SETFILE`.
Use the validated short-PIO SPI driver from proposal 0152 and supply the
device's stock C3 firmware through the Linux firmware loader.

Load the same media and VB2 modules as for the front camera. In video
mode, the rear pipeline exposes one capture format, 2016×1512 BG10,
with a 4032-byte row stride. The sensor powers up, verifies the C3
firmware, and starts streaming when buffers are queued. STREAMOFF
stops both devices and releases the rear rails.

### Front and rear cameras on one boot

Include `g955n-cam0-dual-video.dtsi` with the rear sensor, C3 SPI,
and rear I²C fragments to register both video devices. The dedicated
`camera-dma` node is the sole CAM0 IOMMU client, and both receivers
use its DMA device. An active stream holds CAM0 until STREAMOFF or
close. Another stream start returns `EBUSY` so it can be retried
when the first camera stops.

Build the camera HSI2C and SPI variants with proposals 0151 and
0152. Use the S2MPB02 module that registers the rear camera rails
from DT. The older torch-only build leaves the rear subdevice
waiting for `comp-avdd` and prevents its video node from registering.
When preprocessing a decompiled board DTS with GCC, pass `-undef`
so the `linux,code` GPIO key properties keep their original names.

Use the rear camera's DT modalias to load the S5K2L2 module, and
load the common receiver in video mode as for the front camera.
The front and rear launchers use V4L2 and GStreamer Bayer conversion.
The launchers select by receiver name because `/dev/videoN` numbers
depend on probe order.

For an offline dual-camera Ubuntu image, pass
`--mainline618 --mainline-modules /path/to/6.18.0-g955n-release`
and `--camera-firmware /path/to/companion_fw_2l2_3h1.bin` to
`scripts/build_rootfs.py`. Supply the reviewed module tree from
the matching dual-camera BOOT. The builder installs the
GStreamer plugins on a fresh build, verifies the camera
module release, stages the private C3 firmware, and enables
the receiver service and both desktop launchers. With
`--finalize-only`, the build volume must already have the
GStreamer plugins. Keep the BOOT and root filesystem from the
same configuration.

### Rear lens qualification

An opt-in `g955n-rear-ak7371.dtsi` fragment connects the Korean board's
AK7371 to the rear V4L2 sensor. Apply proposal 0155, build with
`CONFIG_VIDEO_AK7375=m` and `CONFIG_VIDEO_V4L2_SUBDEV_API=y`. Build
the CSIS receiver with media device registration and both
`CONFIG_VIDEOBUF2_V4L2` and `CONFIG_VIDEOBUF2_VMALLOC` enabled.
The fragment uses the lens-aware CSIS0 compatible without a
legacy fallback. The receiver matches it only with VB2 streaming.
Older receiver modules cannot bind that topology, and BOOT
preflight rejects a lens topology that still allows the legacy
receiver to bind. Stage the lens and updated receiver modules
before booting the fragment. The rear camera's async sensor
notifier waits for the linked lens before registering capture.

The lens subdevice provides `V4L2_CID_FOCUS_ABSOLUTE`.
Verify the device and supplies with small moves before broader
optical testing. This interface provides manual positions.
It does not implement an autofocus algorithm. Keep the fragment
out of the working BOOT until the corrected graph is verified
on the handset.

## Color cameras for PipeWire applications

On Ubuntu 24.04, the standard WirePlumber V4L2 monitor discovers both
receivers but cannot negotiate their 10-bit Bayer output. The optional
`g955n-camera-source` adapter publishes named front and rear YUY2 sources
using GStreamer's Bayer conversion. When a client starts capture it
finds the streaming V4L2 node by the receiver's platform bus identity,
then opens it until the last client stops. Adding a lens can change the
video index within the receiver. The hardware allows one camera
stream at a time. Both stable V4L2
paths remain available for diagnostics and the Wayland preview launchers.

Build the adapter for AArch64 with `compat/camera/build-source.sh OUTPUT`
on the target release or an equivalent build environment. Build
dependencies are `build-essential`, `pkg-config`, `libpipewire-0.3-dev`,
`libgstreamer1.0-dev` and `libgstreamer-plugins-base1.0-dev`. Pass the
resulting binary as `--camera-source` to `scripts/build_rootfs.py`, together
with the documented modules and `--camera-firmware` inputs. The image
builder stages the adapters as user services for the graphical session
and disables only the two unusable raw PipeWire nodes.

The current integration uses the WirePlumber 0.4 configuration format.
Moving to a different WirePlumber configuration format requires
revalidating source discovery and camera permissions on that release.

The rear V4L2 path selects the C3 raw Bayer output before streaming.
This routes the S5K2L2 pixels to the Linux capture path for host color
conversion. The companion firmware is still loaded and the four-lane
CSI receiver configuration is unchanged. Verify the rear camera under
a known lit scene when qualifying a build. Frame delivery and valid
sample sizes alone do not establish useful optical output.
