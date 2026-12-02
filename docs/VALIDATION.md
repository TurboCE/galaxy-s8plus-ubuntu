# Hardware validation

### 2026-12-03 — live S2MM005 DisplayPort Configure ACK

The restored USB host role started xHCI in the dry sink/DFP state. Both
root hubs appeared, but the attached dock and storage were absent from
the USB bus in this connection. No filesystem transfer was attempted.

On the retained BOOT, the first live DisplayPort trial verified the
Discover Modes, Enter Mode and Configure responses with pin assignment D.
The partner capability was 0x00000c05 and the initial status 0x0000001a
had HPD low. The updated trial additionally waits for a post-Configure
HPD event. It built for ARM64 with W=1, and mocked tests passed for USB
and display pin choice, unsafe attach, absent monitor, timeout and
post-Configure HPD. A Configure ACK is not a display training or scanout
result.

### 2026-12-01 — USB host trial and DisplayPort mailbox checks

TWRP showed on the handset after the recovery reboot. The Mac did not
enumerate the phone in its USB device tree or ADB list, including after
the direct cable was reconnected. The BOOT deployment requires verified
root recovery access and did not write any partition. USB 2.0 keyboard
and mouse input and RTL8153 link/traffic remain unverified on the new
kernel.

The S2MM005 DP mailbox module compiled for the exact ARM64 kernel
configuration with `W=1`. A host-side check exercised the Status ACK
parser with a valid VDM, six invalid headers and an I2C error. The
firmware mailbox reads, pin assignment, live HPD and an HDMI display
mode still need handset evidence.

An updated ARM64 `W=1` build added the Discover Modes capability and
Enter Mode/Configure acknowledgement snapshots. A host test covered
those three valid responses, a missing data object, a NAK, a zero
object position on a Status response and an I2C transfer failure. The
snapshots do not change Type-C pin assignment.

DWC3 source review found that system resume can reinitialize the
USB2 PHY without reapplying the host role. Patch 0017 restores the PHY
core's stored role during initialization. The ARM64 rebuild and the
BOOT/CAM0 image checks passed. The image remains pending flash and
physical resume verification.

## 2026-12-01 — powered USB-C dock

- After replacing the S2MM005 status module and rebooting the retained
  6.18 BOOT, the phone remained a power sink and became the USB host.
  The tested VIA Labs hubs and Alcor reader enumerated at 5 Gb/s. The
  standard USB mass-storage module bound the reader and registered two
  SCSI removable-disk devices. Media read/write and charging current
  were not tested. Wi-Fi and the desktop remained reachable.
- The 480 Mb/s xHCI root hub had no connected device. Added the missing
  PHY role callback, matching Samsung's D+/D− pulldowns and releasing
  forced UTMI VBUS validity in host mode. The ARM64 kernel and host
  modules built successfully. The BOOT candidate retained both DTBs and
  the ramdisk and passed the SM-G955N and CAM0 image checks. It has not
  been flashed. USB 2.0 enumeration and GNOME keyboard/mouse input
  remain unverified.
- The dock's RTL8153 enumerated, but the retained kernel did not export
  the PHY library stubs required by the matching Ethernet module. The
  new kernel build includes those stubs. The installed DRM drivers
  exposed the internal panel only. External HDMI output through
  DisplayPort Alt Mode remains unqualified.

## Current Linux 6.18 status

The 2026-11-30 checkpoint uses Ubuntu 24.04 on the native
6.18 SM-G955N BOOT. The older table below remains a record
of the initial Samsung-kernel work.

- GNOME Wayland, Mali-G71 Panfrost, the DECON panel, front
  and rear V4L2 capture, Wi-Fi, simultaneous PipeWire playback
  and capture, RTC s2idle resume and a 45-package Noble upgrade
  have current handset evidence below.
- Linux exposes the BCM4773 IIO sensors, NFC, the MAX77865
  battery current and the removable SD host. UPower and
  SensorProxy are integrated. NFC tag reads, Qi charging and
  a responding microSD card remain unqualified.
- Ubuntu Location Services receives network positions and
  receiver NMEA. Satellite positioning still needs a repeatable
  field result on 6.18. Fingerprint integration needs the
  stock trusted service path. LTE is outside the current
  acceptance scope.

Status date: 2026-11-19. Android discovery does not prove end-to-end operation.
Native Ubuntu 24.04 userspace has booted on the phone under systemd.
No row may become PASS from configuration or compilation alone.

Runtime capture tooling exists in scripts/collect_linux.py; it refuses an
unexpected kernel/DT. Stock dmesg was denied and kernel logcat returned no
entries. Thus neither stock nor Ubuntu logs have been certified clean.
Fifty-one host tests pass at the native-GNOME checkpoint; these are tooling checks, not hardware acceptance tests.
BOOT-only trials recovered concrete panic logs: the initial gzip decoder mismatch
was fixed and unpacking succeeded on the second trial. That trial then panicked
in ABOX regcache initialization and failed USB gadget binding. The third trial
with the ABOX ordering and Samsung USB selection fixes reached a native shell
over its own G955N USB serial function. Live identity/uptime/mounts and raw dmesg
were captured, with no kernel panic and taint 0 in that capture. GPU/ION nodes,
two ALSA cards, battery interfaces and WLAN/rmnet interfaces enumerated; these
are not end-to-end feature passes. Initial-console and firmware errors and
unsupported-syscall diagnostics remain. A later verified installation replaced
USERDATA and BOOT under the owner's authorization. First Ubuntu status reports
systemd running, zero failed units, Ubuntu login and successful growth to 113 GiB.
The first Ubuntu raw-log audit has 285 error-priority and 1811 warning-priority
lines; this includes vendor informational messages at incorrect priorities and
real issues. It is not a clean-log result. No global severity filter is applied.

| Feature | Android baseline evidence | Ubuntu acceptance test | Ubuntu status |
| --- | --- | --- | --- |
| Boot / storage / USB recovery | ADB authorized, stock 4.4.111; partition names readable | Repeated cold boot, logs, ext4 read/write, recovery path | FAILED stability: kernels22/24/25/26/27 suffered unexpected reset or hard hang. Last verified running kernel27 passed13 desktop DPMS cycles then hung; a later greeter boot also stopped responding. BOOT backups/full readbacks and protected-partition hashes were verified before authorized installations. Kernels28/29 build/pack but are not deployed; proposal32 is object-tested only. No current SSH/USB-console response. See kernel26-power-investigation.md and compiler-reference-comparison.md |
| Display / touch | SurfaceFlinger active; input proc access denied | Correct resolution, touch coordinates, rotation, brightness | PARTIAL: persistent GDM account-tile repair passed owner-confirmed account touch, password and desktop entry after reboot on26, without injected Return/autologin. Native1440x2960 works; later27 actual PAM login also succeeds remotely. Screen-power hard hangs remain; physical touch latency, dynamic rotation and automatic brightness are unqualified |
| GPU | Mali-G71, r16p0, GLES 3.2 renderer | EGL renderer Mali/Panfrost, actual rendered frames and sustained workload; reject llvmpipe | The verified kernel36 build defaults to GNOME Mali-to-DECON DMA-BUF output. GDM touch login, fullscreen and repeated display off/on passed before and after a warm reboot. Physical response latency and full suspend remain open |
| LTE data | Telephony service dump collected privately | SIM registration, mobile-only DNS/HTTPS, reconnect after suspend | Kernel36 reports modem OFFLINE. Native modem boot and modem-control integration are pending; owner reports no SIM |
| Calls / SMS / VoLTE | No call/message test performed | Incoming/outgoing calls with two-way audio, SMS, carrier IMS registration | Not tested; no SIM |
| Wi-Fi 2.4 / 5 GHz | Framework dump collected privately | Separate association + traffic test on both bands, reconnect | Partial: three explicit disconnect/reconnect cycles per band, each with bound-interface TLS HTTP 200 and 254968-byte download at 2467/5745 MHz; original profile restored, same boot. Full suspend/resume pending |
| Bluetooth | Framework dump collected privately | Discovery, pairing, audio and reconnect | Kernel36 BlueZ discovery received 18 BLE advertising reports with the ROM/H4 controller; firmware/pairing/audio/resume pending |
| GPS / GNSS | Location service dump collected privately | Fresh fix through Ubuntu Location Services | Kernel55 field trial passed through GeoClue with 144 receiver fixes and 246 satellite reports. GeoClue reported a best accuracy estimate of 1 m. Independent position error and repeatable time-to-fix are unmeasured |
| Accelerometer / gyroscope | LSM6DSL listed by sensorservice | Live samples respond to motion; units, axes, timestamps | Kernel36 streams both through IIO. GNOME uses SensorProxy for accelerometer orientation, previously verified against controlled poses. Physical gyroscope response and axis calibration remain open |
| Other sensors | LPS22H pressure listed; full sensor list private | Magnetometer, pedometer, proximity, light and calibration | Kernel36 reads magnetic and light records and a zero step total while stationary. GNOME's light response passed a controlled shade trial on kernel32. Compass calibration, actual step increase and proximity remain open |
| Cameras | Camera service dump collected privately | Front/rear preview, capture, video, autofocus and flash | Not tested |
| Audio | Audio service dump collected privately | Speaker, earpiece, microphones, headphone jack and routing | Kernel36 GNOME playback and primary microphone capture passed through scoped RDMA0 and WDMA1. Audibility, microphone acoustic quality, other inputs/outputs and suspend recovery remain open |
| Charging / battery / thermals | Power service dump collected privately | Current/voltage/temp telemetry, controlled charge and thermal limits | Not tested |
| CPU scaling / idle | No measured Android baseline | Both cluster frequency response, idle residency, unchanged governor and thermal policy | Partial: bounded CPU0/CPU4 load completed, both frequencies changed and both idle states advanced, policy unchanged, peak observed 54 C. Battery draw/full thermal/suspend qualification pending |
| Suspend / resume | No Ubuntu evidence | Measured idle draw, wake sources, repeated resume with radio/GPU recovery | Not tested |
| NFC / fingerprint / iris | No end-to-end baseline tests | Device enumeration and actual sensor/service operation | Not tested |
| USB OTG / external display / SD | No end-to-end baseline tests | USB/SD hotplug and read/write; external display explicitly deferred | USB OTG/SD not tested. Owner explicitly deferred HDMI/DisplayPort Alt Mode feature work until both core ports finish and a new user instruction authorizes it; no automatic resumption |
| 5G NR | Unsupported hardware | Not applicable; do not confuse with 5 GHz Wi-Fi | Not applicable |

Samsung Pay/Knox and proprietary Android apps are not Linux peripheral drivers;
their availability cannot be guaranteed by hardware enablement.

Later bring-up evidence: physical console text was confirmed by the owner during
an explicit unblank/scanout test while keeping fb0 open. Closing the fd disables
the panel in the Android-oriented DECON release path. A correction is built;
normal boot persistence and GNOME login remain pending. Ubuntu Desktop packages
are installed with a temporary CPU/fbdev presentation path. This is not GPU
qualification. Short-power-key logind shutdown is temporarily disabled after
previous-boot journals proved it caused repeated charger-connected restarts.

Desktop failure isolation: installed packages are not desktop acceptance. Kernel
10 repeatedly panicked in fimc_is_ixs_video_querycap while WirePlumber enumerated
camera nodes, including with GDM/presenter disabled. Patch 0011 fixes five stale
QUERYCAP driver-data casts; build passes, hardware regression pending. Temporary
WirePlumber masking stops that trigger and is not a camera or audio fix.

Kernel 11 checkpoint: owner confirmed physical manual login and desktop using
touch/on-screen keyboard. Former ISP QUERYCAP panic does not recur in the five
explicit node probes or re-enabled WirePlumber/GDM startup. Existing V4L2 bad-caps
and format-description WARNs remain (taint 512); no clean-kernel acceptance is
claimed. Hardware GPU EGL probe still faults in the private compatibility prefix.

Independent hardware audit also observed CPU0/CPU4 ondemand frequency changes
and WFI/deeper CPU idle residency. This does not qualify system suspend, power
consumption or peripheral resume. Kernel 11 still has real audio/VTS/ISP issues
and taint 512; candidate fixes must be retested on a fresh complete boot log.

Overnight checkpoint: no audible tests, microphone capture or user motion/pairing
requests while the owner sleeps. Code/native metadata tests may continue. Kernel
15 had one captured Abox SysMMU panic during broad audio probing; global/user
WirePlumber masking is only isolation. A privately installed patched ALSA plugin
and hash-guarded UCM scope passed install/read-only checks. A bounded 30-second
gdm trial loaded the private plugin, retained Speaker Gain 0 and exposed only
Off/HiFi, no Pro Audio/capture profile. Nevertheless its kernel interval contains
211 special PCM/backend/VTS events. No reboot occurred, but this disproves complete
probe isolation; default WirePlumber stays masked and audio cores were stopped.
The current running kernel is not the newly built audio-ownership candidate.
Fresh image overlays preserve the same global mask; a build cannot silently
reactivate unrestricted stock probing.

Android graphics dependency checkpoint: a real stock hwservicemanager set its
own ready property through the Bionic property server in a private namespace;
separate-process reads and host mount/process cleanup passed. A subsequent HWC
open diagnostic reached real HWBinder but timed out waiting for the absent
graphics allocator 2.0 service. Its automatic start request was rejected rather
than acknowledged artificially. No ION/Mali/display/audio/block nodes were
exposed. This diagnoses dependencies, not accelerated desktop output.

Stabilization checkpoint: patches 0022–0025 correct binary I/O error propagation,
framebuffer offset mapping, success-message priority, and PHY-clock lookup/bounds.
Their integrated BOOT candidate passes build/image checks but has not been
deployed; do not attribute these fixes to running kernel 15. The camera
firmware-selection lifecycle, L2 timeout recovery and full PCIe clock-failure
unwind remain unresolved. Current and previous kernel evidence is saved privately
with hashes; persistent journaling is installed without hiding priorities.

The installed v2 audio scope additionally requires verified control/PCM INFO,
rejects unvalidated endpoints, and resolves PCM through independent configuration
instead of user-overridable aliases. A 21-second muted trial exposed Off/HiFi and
the speaker sink; traces in both policy and core opened only pcmC0D0p. Both mapped
the same reviewed private module. No microphone samples or playback samples were
sent, no reset occurred, and the test services were stopped. Default policy stays
masked pending broader qualification; this is not kernel DMA-fault acceptance.

Later graphics runtime checkpoint: original allocator startup and exact HWBinder
registration/termination passed after private inode permissions were corrected.
Host namespace/process/property state was restored and host hwbinder permissions
were unchanged. This used no ION/GPU/display/audio node and called no allocation
method; it does not qualify desktop acceleration or camera/audio drivers.


### Native GPU-to-panel handoff checkpoint

Kernel24 and the private Android/HWC compositor completed two bounded 8-second
panel-pattern trials. The first clean ownership/IPC trial retained Mali-G71
OpenGL ES3.2, accepted at least60 HWC presents, advanced the two DECON frame
counters by78 each and DSIM by83, and received/waited real present fences.
The test pattern intentionally changes at10Hz; this is not a frame-rate benchmark.
Both trials restored GDM and the native presenter, removed private processes,
retained host mount/property state, boot identity and taint0, and recorded no new
kernel fault signatures. Physical color confirmation is separately pending.
GNOME remains on its original CPU rendering path; a pattern compositor pass is
not desktop/app/touch/suspend qualification or resolution of kernel22 corruption.

Actual failures corrected during these trials:
- Prepared the Android graphics/fb0 alias using the existing native fb0 rdev.
- Supplied a separate private128MiB /dev/shm for17MiB scene buffers; increased
  only the compositor file-size limit from4MiB to128MiB. Logs remain bounded.
- Passed the output from scene rendering through the output-aware renderer
  dispatch; the previous NULL target produced No native window set and invalid
  framebuffer draws. Ordinary modern renderer dispatch remains available.
- Captured original Android log datagrams and obtained a real FMQ CHECK failure;
  syscall tracing proved /dev/ashmem EACCES followed by mmap EBADF. Set only the
  new private Ashmem inode to graphics-group access for the composer scope.
- Exposed the existing private fimg2d node for display scope. A second successful
  run eliminated the prior repeated libacryl missing-device/performance errors.

The coordinator uses exact source/library manifests, a systemd deadline and
independent display restoration. Debugger/tracer runs cannot qualify a panel
pass. Vendor/runtime outputs, syscall traces and device identifiers stay private.
Private evidence: compositor-build/panel-{ashmem,g2d}-result.json, preceding
failure/debug/trace results, output-dispatch-build.log and current-host-tests.log.
Existing optional-extension/property/log-directory findings remain recorded;
no blanket error filtering or fake HWC/fence/property success was introduced.


### Real Wayland client and EGL thread-state fixes

A private Mesa9 es2gears client now completed the bounded8-second trial on
Mali-G71, reporting252 rendered frames/5seconds (50.319FPS) at its300x300 window.
The full1440x2960 HWC output accepted420 presents by7.2seconds, with DECON frame
counters advancing468/467 and DSIM472. Both client and compositor remained alive
until supervised cleanup. Real fences, private process cleanup, unchanged host
state, restored GDM/presenter and taint0/no new kernel fault signatures passed.
No preload, debugger, fabricated seat capability or GL success override was
active in this passing run. This is a short client/scanout proof, not GNOME,
input, app-suite, thermal, suspend or long-term acceptance.

Source fixes and direct evidence:
- RGBX EGLConfig on an always-RGBA Wayland native window caused EGL_BAD_MATCH.
  Patch0008 selects the actual EGL native visual on the hidden Wayland window
  before the original driver validates it; HWC/null platforms are unaffected.
- Original Mesa EGLUT unconditionally destroyed a NULL keyboard for the legal
  initial seat capabilities=0. A real gdb stack and exact source confirmed it.
  Patch0009 guards transitions and repeat-timer ownership; patch0010 reports the
  actual renderer after successful real EGL context binding. These affect only
  a separately built private fixture, not the installed system Mesa package.
- Hybris's get hook deliberately rejects Bionic key0, but direct glibc creation
  could return that valid host key. Native tracing showed successful EGL binding
  followed by lost EGL state at the first glCreateShader and a Mali NULL-state
  failure during drawing. Patch0011 keeps host key0 reserved if allocated,
  returns nonzero Bionic keys and consistently rejects invalid zero set/delete.
  Existing host key0 ownership is preserved. Actual-hook Linux pthread tests
  passed thread isolation/destructors, existing host-zero preservation and128
  reuse cycles; the former create/get mismatch was reproduced separately.
- The actual Mesa keyboard callback passed ASan/UBSan no-keyboard/repeated grant/
  removal/timer ownership checks. Thirty host guard tests and both target builds
  passed. Private runtime manifests pin the client and diagnostics before any
  display change; diagnostic/interposition runs cannot qualify a pass.

Private evidence: compositor-build/panel-client-key-result.json, earlier
client-{visual,debug2,safe-debug,safe-trace*} results, pthread-key-model.log,
keyboard-model/, client-build.log and pthread-key-build.log. GNOME46's source
selects the X11 nested backend for --nested; launching it directly as a Wayland
client of this HWC compositor is not an available integration route. A working
accelerated client/compositor does not silently replace the current GNOME session.


### GTK4 and private working-directory correction

The unchanged system GTK4/Zenity application completed a separately reviewed
20-second HWC trial, reporting actual Mali-G71 binding from the private EGL
library, with no preload or debugger. Client/compositor remained alive, real
presentation/counter progress, namespace cleanup, display restoration, same boot,
taint0 and no new kernel fault signatures passed. Fontconfig errors disappeared.
The ordinary8-second renderer/client scopes remain separate; the20-second scope
requires the fixed hash-pinned GTK client. Host guard tests now total31.

The font errors were not allocation exhaustion or solved by cache alone:
nsenter --wd=/ opens that directory before namespace entry. It retained a
working directory outside the chroot and getcwd failed (also seen in earlier
gdb logs). Fontconfig canonicalizes its relative reject globs and mislabeled
that path failure as out of memory. All property/buffer/panel nsenter entry
points now use --wdns=/, resolved after namespace/root entry. The panel guard
checks actual root/CWD identity and every child explicitly starts at /. Font
cache is separately read-only; no host cache is rewritten.

Enabling GTK4's OPENGL debug flag exposed another upstream diagnostic-only bug:
find_egl_device unconditionally requests eglQueryDisplayAttribEXT even when the
required EGL device-query extension is absent; libepoxy aborts correctly. That
flag was introduced only for this diagnostic and is not part of normal startup.
Normal GTK GPU drawing works without it. Optional private EGL reporting uses
real driver glGetString only after successful eglMakeCurrent, once per thread/
context, preserving results and all capability lists. It supplies the required
renderer evidence without using that unsupported diagnostic route. No fake
extension/device or error-return override was added; the GTK debug-path issue
remains separately recorded, not claimed fixed in the system GTK library.

Private evidence: compositor-build/panel-gtk4-cwd-result.json and preceding
GTK4 failures; egl-report-build.log. The current GNOME session still uses its
previous CPU path. Source for a potential X11 EGL connection was located in
pinned Droidian/libhybris and a public same-GPU S8 reference; neither reference
is device qualification or permission to copy another device's binaries.


### X11 bridge, ownership repair and GNOME GPU startup

The owner confirmed the repeated red/green/blue pattern on the physical panel.
The optional private X11 bridge then passed48 every-pixel color readbacks, a
96x64 to128x96 resize, two EGL initialization/termination cycles and full buffer
teardown on Mali-G71. Real Xwayland/HWC presentation, private process cleanup,
restored GDM/presenter, unchanged host state, same boot, taint0 and no new
kernel fault signatures passed. It uses GPU drawing with synchronized CPU
XPutImage transfer; zero-copy presentation and desktop performance are not
qualified by this result.

Only six LGPL-noticed X11 files are selected from the hash-pinned public
mur44ev/postmarketos-samsung-s8-gpu reference, with its MIT modification license.
No reference musl/linker/gralloc/kernel/firmware patches or foreign binaries are
imported. Patch0013 adapts the current native-window ABI, bounded real fences,
actual XVisual/channel conversion, resize/format checks and display lifetime.
Patch0014 extends the private window-system callback table; packaging rejects
mixed old/new plugin ABIs. Real driver config validation precedes X visual
translation. Default builds do not enable the optional X11 route.

An actual local-handle double free was traced to the common gralloc1 release
branch. The Android gralloc1 contract and the owner's driver disassembly agree:
locally allocated handles are deleted by the driver; imported handles require
manual deletion only without RELEASE_IMPLY_DELETE. Patch0015 also preserves
ownership on failed release. An ASan/UBSan model of the actual branch passed all
eight local/imported, capability and error combinations; the original branch
reproduced real ASan use-after-free. No blanket capability quirk is used.

GNOME46 itself subsequently passed a20-second bounded X11 compositing-manager
startup on Mali-G71/GLES3.2, with a real high-priority EGL context, GNOME Shell
started message, live Xwayland/compositor, HWC/counter progress and all outer
cleanup/restoration/kernel guards. The first trial stopped because its private
environment lacked the real system bus. A second exposed Xwayland's inherited
4MiB file limit during RandR resize. The reviewed GNOME-only scope now binds
the actual native system bus socket, supplies a private monitor configuration
and allows128MiB framebuffer files for Xwayland, as already done for tinywl.
A socket bind is actual IPC access, not read-only IPC. Other scopes cannot
enable this access. All new private child PIDs are cleaned, including DBus
activation children outside the initial process groups.

This is a startup/presentation checkpoint, not a finished accelerated login
session. Current ordinary GNOME remains on the CPU path. Touch forwarding,
application compositing, full-size performance and normal session integration
remain pending. PID namespace versus native Polkit/logind identity causes
authorization warnings in this test; calendar registry, portal/FUSE/PipeWire,
DPMS and optional service warnings remain recorded, not hidden or claimed fixed.
The gralloc repair is separate from the unresolved old kernel22 corruption.

Validation:33 host guard tests, actual-branch ownership sanitizer model and
final incremental X11 cross-build passed. Private evidence: panel-owner-repeat,
panel-x11, panel-gnome, panel-gnome-x11 and panel-gnome-x11-sized result JSONs;
x11-platform-final-build.log, x11-host-tests.log and
gralloc-ownership-model-final.log under artifacts/compositor-build/.


### Real touch, full-panel geometry and physical popup coherency

The owner confirmed the physical RGB pattern, then a720x1480 GNOME desktop
scaled by the parent to the1440x2960 panel with real touchscreen interaction.
The60-second interactive trial recorded13 actual contacts delivered with
nonzero Wayland serials. The actual Mali-G71 client also passed six complete
window-to-GNOME-overlay pixel comparisons. This is an experimental standalone
GNOME session, not permanent GDM integration or all-feature acceptance.

Patch0016 forwards genuine touchscreen down/motion/up/frame/cancel events, keeps
contact motion on the original surface, tracks device destruction and advertises
only currently present touch/keyboard/pointer devices. The private scope exposes
only the sysfs/rdev-verified sec_touchscreen event0, root-only, with an unchanged
copy of its real udev record on a private read-only metadata mount. A hash-pinned
Ubuntu seatd0.8.0-1 executable brokers actual input descriptors; its package is
only extracted privately, with no host package/service activation. No uinput or
synthetic touchscreen device is used. XTest actions in the separate pixel/UI
fixture are explicitly synthetic and cannot qualify physical input.

Patch0017 offers a process-private2x output scale. GNOME initially rejected the
private monitor configuration because xrandr's two-decimal refresh rate lost
precision, then selected the advertised5120x2880 preferred mode. The owner saw
cropped content and unresponsive controls despite16 real touch events. The
controller now derives the precise rate from actual pixel clock/totals; the
next trial retained720x1480 and the owner confirmed geometry and basic touch.
GNOME60 requires the fixed client, reviewed native bus/input/broker and actual
delivered contacts, with enlarged bounded runtime/independent restoration.

Two genuine X11 producer defects were also repaired: patch0018 reports unknown
retained contents as age0 instead of the hardcoded age2; patch0019 presents real
queueBuffer submissions in submission order, validates ownership, waits actual
cancel fences and avoids reading a loaned cached buffer on a no-submit swap.
Actual-method ASan/UBSan checks passed out-of-order submission, duplicate/foreign
rejection, cancellation and no-submit retention. The old methods reproduced a
wrong-buffer presentation. These repairs alone did not cure physical flicker.

The owner's calendar popup still alternated with its old background even while
automated GNOME-overlay samples were stable. The final fault was downstream:
one wlroots swapchain token wraps an EGL surface that rotates native buffers,
but the modern scene path used only the outer token's history. Patch0020 reads
the renderer's native history after binding, including unknown=0, before
computing repaint damage; Android's unjustified age+1 adjustment is removed.
Modern renderers without this hook retain their own swapchain history. An
actual-selection sanitizer model reproduced background/popup alternation with
the old path on its second native frame and passed eight alternating frames
with the fix. The owner then confirmed the calendar remains visible without
flicker on the real panel. X11/internal-only checks had missed this final stage;
that earlier result is not presented as physical popup qualification.

Automatic popup checking and owner checking are separate modes: the owner mode
never opens/closes the calendar automatically. The fixture retains Xlib
extension libraries until XCloseDisplay, fixing its own diagnostic teardown
fault. Xwayland no longer advertises MIT-SHM on this SYSVIPC-disabled kernel;
Wayland SHM transport still works. Private namespace cleanup includes all new
child PIDs, including session-service activations outside initial process groups.

Validation:38 host guard tests, X11 submission/native-history sanitizer models
and final target builds passed. Private evidence: panel-gnome-{composite-final,
touch,interactive,touch-final,scaled-mode,submission,popup,native-history}-result
JSONs and corresponding manifests/build logs under artifacts/compositor-build/.
The ordinary login session still uses the prior CPU path pending normal-session
integration. The pre-existing account-row touch-activation workaround, native
Polkit/session identity, optional calendar/portal services, long-term stability
and other hardware features remain open; no blanket error-free claim is made.


Native-history follow-up: the completed60-second trial passed actual pixel
composition, five genuine delivered contacts, private cleanup, host-state
restoration, same boot/taint0 and no new kernel fault signatures. Bounded live
reports directly showed swapchain age1 while the bound native EGL buffer age
was3 (and0 during initialization). This confirms the history mismatch on the
actual device; the fix uses the genuine3 rather than forcing permanent full
redraws. The owner confirmed the physical calendar remains steady. The
ordinary GDM/CPU session was restored after the bounded experiment.


### Host-PID GNOME session precursor

A separately reviewed20-second host-PID GUI trial passed actual Mali-G71 GNOME
startup, six client/overlay pixel checks,20 stable popup samples, both private
and host-GUI cleanup, restored display services and no new kernel faults.
Only Linux GNOME gets a separate mount namespace and a fresh read-only procfs
using real host PIDs; the Android manager/HAL/compositor retain their private
PID/proc view. Capability sets are all zero and no-new-privileges is verified
before the fixed unprivileged command. Parent-death cleanup, source/ELF pins,
unit deadlines and independent restoration remain active.

The root broker uses an inherited private socketpair with actual descriptor
passing/process status. Host cleanup rechecks the unique GUI mount namespace
and unit cgroup before signaling each process; it cannot scan-kill the native
or Android mount namespace. Failed setup logs remain in the result. The first
setup exposed util-linux propagation on a chroot directory that is not a mount
point; unchanged propagation plus the actual private proc mount fixed it.
Native Polkit requests no longer refer to nonexistent namespace-local PIDs.
Actual PAM/local-session authorization, optional services and permanent GDM
integration are still pending. No permission result is overridden.

Validation:42 host scope guards passed. Private evidence:
compositor-build/panel-host-gnome-proc-result.json and preceding setup failures.
The ordinary native X server is independently confirmed at1440x2960/depth24;
its direct X11 EGL route remains an additional integration option to verify.

## Ordinary GPU GNOME login checkpoint — 2026-11-19

The owner authenticated manually through GDM into Ubuntu GNOME46; the installed
session was ubuntu-g955n, ordinary UID/GID1000, native seat0/X11, with real PAM.
Actual GNOME renderer: Mali-G71. The process maps the private EGL library,
libGLES_mali and gralloc.exynos5; swrast is absent. No global Android properties
or Android graphics daemon is needed. Three consecutive six-color client/overlay
and20-sample calendar-stability trials passed with the same shell/boot, taint0
and no new kernel fault signatures during the passing interval. The original
real GNOME GLES helper, including teardown, exits0 after the gralloc-lifetime fix.
Panel commit intervals reached1798–1800 requests/30s; do not interpret these as
measured rendering FPS. Presentation remains XPutImage/CPU copying. Physical
smoothness, long-term suspend/cold-boot and broad application/API tests remain
separate. The CPU GDM greeter still needed a Return key to reveal its password
prompt. Earlier failed checks/kernel-userland fault messages are retained and
not filtered from history. Private evidence: artifacts/native-gpu/*-probe.log,
*-gles-preflight.log, real-session-keyboard-check.log and target session JSONs.


## GDM touch / boot prerequisite repair checkpoint

Owner-confirmed account touch, password entry and desktop login now pass with
the GDM-only account-tile re-entry repair; ten event fixtures pass. Cold-boot
regression remains pending. This replaces the prior Return-key workaround.
The same login exposed missing original SYSTEM mount after reboot, so that
shell used the real software fallback. Requiring read-only preparation before
GDM restores a real Mali-G71 GLES helper pass; a fresh GPU session still needs
verification. See greeter-touch-validation.md. These bounded passes do not
qualify kernel stability or remaining peripherals.


### Kernel26 reboot / manual GPU login checkpoint

Kernel26 with proposal29 was built and installed to BOOT only. Whole-partition
readback passed; RECOVERY/EFS/CPEFS/RADIO hashes remained unchanged. Its config
matches kernel24 exactly (normal CPU idle); ramdisk/DTBH bytes match the prior
working image. Live build26, cpuidle off=0 and taint0 were verified after reboot.
GPU preparation completed before GDM and original SYSTEM is ro,norecovery.

Five actual DPMS off/on cycles returned suspended/off then active/on with the
same boot and taint0. The owner then confirmed smooth password entry and desktop
entry after reboot using touch. The ordinary GNOME shell reports Mali-G71,
loads private EGL/Mali/Exynos gralloc and no swrast. Three actual six-color
client/overlay plus stable-calendar trials passed with the same shell/boot,
taint0 and no new fault signatures in that interval. All54 host tooling tests
pass; extracted DPP lifetime/power-race tests pass separately.

This is bounded acceptance, not long-term stability or clean-log completion.
The raw initial kernel audit still contains vendor error-priority messages and
real open driver/compatibility issues. Sensor/audio/LTE/rotation/brightness goals
remain open. Private evidence: artifacts/panel-safety/{install-receipt.json,
power-cycles26.json,normal-login26.json,session26-verification.log,
kernel26-initial.raw,kernel26-initial-audit.json}.


### Later kernel26 power failure

The preceding kernel26 bounded passes remain their actual intervals. A later
GPU-desktop power trial hard-hung; after manual recovery, a second repeated DPMS
trial also hard-hung without physical input. Kernel26 is not stability-qualified.
See kernel26-power-investigation.md for retained RCU fault-site evidence, KASLR
handling, live host capture and the unqualified primary-QoS proposal30.


### Offline fault attribution / recovery source check

The matching-image decoder passes14 scope/relocation/input-preservation cases.
It decodes actual kernel27's stack-check caller as the secondary safe handler
and rejects damaged kernel26 input. Proposal32's actual disabled-logging
watchdog path and eight enabled CPU paths pass sanitizer fixtures; the actual
AArch64 object builds without changing kernel29. This is an inactive recovery
source proposal. No new device pass, clean-kernel claim or primary corruption
fix follows from these tests. See panic-decoder-and-safe-recovery.md.


### Restored28 diagnostic floor / corrected30 staging

Following the29 builtin-codec recovery, the ordinary GPU desktop on restored28
completed100 actual DPMS off/on cycles with a bounded421000kHz MIF PM QoS vote.
Every sample observed runtime suspended/active and DPMS off/on; same boot,
taint0. The per-fd vote was released on completion and min_freq stayed208000.
This is a diagnostic pass only; the earlier no-floor28 hang remains a failure.

The fixed GCC7 builder produced30 with genuine legacy-LZ4 builtin156 bytes.
Its actual linked payload was also decompressed and parsed as newc. Source patch
hashes/config and external ramdisk/DTBH match28. Fresh full28 backup and protected
hashes preceded30's BOOT-only write; full readback and all protected comparisons
passed. Boot and no-floor runtime acceptance remain pending at this checkpoint.
Private records: artifacts/ondemand-safety/{mif-qos-power100.log,
packed30-receipt.json,install30-returned-receipt.json}.


### Corrected30 runtime failure / reversible QoS service

30 booted and authenticated through actual GDM password PAM. Three ordinary
Mali GNOME composition/popup trials passed, same shell/boot, taint0. The default
bus-policy DPMS trial completed nine cycles and stopped during the tenth off
operation. Owner confirmed automatic reboot to GDM. Matching retained logs show
an invalid indirect request callback in blk_finish_request through UFS/SCSI
completion; the initiating corruption writer remains unidentified.

On the recovered same30 kernel, a per-fd421000kHz MIF-floor trial completed100
cycles with real runtime/DPMS state checks, same boot and taint0; its vote was
released. The explicit systemd holder passed unit validation and actual stop,
SIGKILL request-count cleanup and restart-readiness checks. Longer intervals and
reboot persistence are pending. No clean-kernel or full stability pass follows.
See mif-desktop-stability.md. Private lifecycle and power records remain ignored.


The installed holder also passed10 further desktop DPMS cycles with five-second
off/on intervals, including actual off-frequency421000kHz samples, same boot
and taint0. Enabled its ordered display-manager requirement and requested a
deliberate reboot for persistence qualification. That reboot result is pending
at this checkpoint; no sensor/audio/modem/rotation completion is inferred.


### Sensor recovery candidate / ABOX integration build

The SensorProxy prototype now persists root-private original-state journals
before sensor mutation. Added a boot/device/lock-checked recovery helper,
firmware/read-only calibration preparation and an example stop/start drop-in.
Nine root-owned isolated recovery cases pass (including preserved foreign bits,
failed-write retry and untrusted/stale records); its real AArch64 build passes.
These pieces remain uninstalled; physical sensors and abrupt-termination cleanup
on the phone are not yet qualified.

The diagnostic builder can now explicitly add reviewed ABOX fixes17..20,
recording the choice in its plan. Candidate31 builds and packs with actual LZ4
builtin verification and the same config/external ramdisk/DTBH as30. The only
extra source patches are those four audio ownership/bounds/locking fixes. No
new BOOT write or audio runtime pass is claimed at this checkpoint.


### Installed31 and signal-wait holder

Fresh independent full30 backup preceded BOOT-only31 replacement. Full readback
and unchanged RECOVERY/EFS/CPEFS/RADIO/PARAM/MISC passed.31 boots with the holder
active before GDM, three ordinary Mali GNOME composition trials pass, and owner
confirmed normal touch password/desktop entry. Actual holder CPU ticks stayed0
for5seconds in do_sigtimedwait; normal termination exited0 and SIGKILL released
its request. An independent guard vote prevented a floor gap during that test.
The runtime policy remains a mitigation, not a kernel corruption fix. Earlier
long-on state failures and the later three60-second off/five-second on30 pass
are distinguished in mif-desktop-stability.md.


### Actual31 sensor capture and SSP sysfs defect

Genuine MCU initialization, read-only original calibration and bounded native
accel/gyro/magnetic/light/step0 records succeeded on31. SensorProxy discovery
worked but actual claims failed; the requested user motion trial yielded no
acceptance data. Both real IIO poll_delay reads were empty. Original show/store
callbacks always returned0, including stores that changed the RAM period.

Patch0026 fixes the counts and unknown-index errors. Extracted original/fixed
functions reproduce/pass under address/undefined sanitizers. The rebuilt backend
rejects empty/non-numeric snapshots before mutation; actual31 negative testing
verified unchanged mask/FIFO/scan/current-period state and no residual lease.
Real IIO rules now request service activation. Candidate service remains stopped
pending32 (same31 chain plus0026), which is building. See
ssp-sysfs-return-counts.md for the failed claim's period-restoration limitation.


### Kernel32 live SSP, brightness and desktop acceptance

32's only source addition over31 is0026; config and external ramdisk/DTBH match.
Actual builtin codec, fresh independent full31 backup, BOOT readback and all
protected-partition comparisons passed. On reboot the native MCU, SensorProxy
and QoS holder start automatically. Actual poll_delay reads/writes work and the
native accel/light claims run. Original calibration initialization preserves EFS.

Owner-confirmed tilt/cover actions produced real SensorProxy orientation changes
and2..189 reported lux. Concurrent read-only backlight capture observed31 distinct
values over1091..11961 raw units. This is bounded automatic-brightness response,
not absolute photometric accuracy. The standard ambient-enabled setting roundtrip
and a five-second constant-brightness off interval were checked/restored; a
separate physical shade-under-off acceptance remains open.

Known upright and left-edge-up poses originally reported bottom-up/right-up.
Changed the measured mount matrix to diag(-1,-1,1); the same maintained
left-edge-up pose then reports left-up. This fixes sensor orientation, not the
still-missing dynamic display rotation backend. Actual SIGKILL of the daemon
restored both complete journals, original masks/FIFO/scan/period settings, and
removed its leases; the service then restarted successfully, same boot/taint0.

A first32 pixel fixture ran behind a genuine screen lock and failed visibility,
without a kernel exception. The verifier now refuses locked/unknown visibility
before any fixture. After owner unlock, all three actual Mali GNOME trials pass.
With a real owner-session idle inhibitor and the MIF mitigation,100 further
actual desktop DPMS off/on cycles passed, same boot and taint0, with native
sensor enable masks recorded. The inhibitor is transient, not an authentication
or permanent power-policy change. Core corruption without the mitigation,
long-term/deep-suspend, audio, modem and physical step/heading work remain open.


### System Monitor install and measured refresh cost

Installed Ubuntu ARM64 gnome-system-monitor46.0-1build1 and confirmed its real
owner-session visible window, Mali/private EGL/Exynos libraries and no swrast.
Included the package in the reproducible image and set the default graph update
to1000ms instead of the package's100ms. Existing user preferences remain editable.

A five-second visible100ms observation used about23percent of all8 CPUs; the
minimized interval was about5percent. A preliminary1s result was invalid because
the window remained iconic and is excluded. After normal application activation,
verified unlocked/visible/panel-on before and after, the same1s view measured
10.18percent overall (kernel1.35percent), versus22.78percent visible baseline.
Per-process percentages use one core as100, unlike the whole-device percentage.
GNOME composition and the app load Mali without swrast, but final X11/fbdev
buffer transfer still has CPU copies; no zero-copy or FPS qualification follows.
Private measurement logs remain under artifacts/system-monitor-*.

### Native GNOME drag baseline

On kernel32 with the ordinary unlocked X11 GNOME session, three drag trials
requested 180 pointer positions each. Each trial observed nine test-window
position changes. Whole-device CPU busy was 20.28–21.29% and median intervals
between geometry changes were 279–300.5 ms. Same boot and taint0 were checked.
These measurements are for the existing CPU transfer path. The direct output
path and before/after improvement are pending.

### System Monitor refresh default restored

At the owner's request, restored the package default of 100 ms. The owner
preference was reset on the SM-G955N and a readback confirmed 100 ms. The
image no longer overrides this key. System Monitor remains installed.

### Direct panel submission build check

The AArch64 DECON helper and a fixture extracted from the pinned kernel
compiled with warnings treated as errors. The fixture checked structure sizes,
the source offset and accepted format enum values. No panel ioctl, on-device
direct presentation or before/after drag measurement was performed.


### GNOME direct-panel trial

Connected the ordinary GNOME Shell's full-screen RGBX overlay output to the
primary Samsung DECON display through its real DMA-BUF. Fixed the aligned
ioctl payload and verified member offsets against the pinned vendor header.
Wait for the previous buffer's release after queuing a replacement on the
DSI timeline. During the explicit trial the old framebuffer pan honors the
same exclusive lease. Kernel32 advanced real retire fences and primary panel
frame interrupts, with taint0. The three-by-three same-boot GNOME drag A/B
measured16.04% to11.15% overall CPU busy and501.5ms to33ms window-coordinate
median update intervals. See gnome-direct-panel-output.md for scope and
measurement limitations. The supervised trial restored the ordinary output.

On kernel32, three direct-output DPMS off/on cycles suspended and resumed
the DECON runtime device. The active GNOME Shell PID and boot ID were
unchanged. Each resumed workload advanced the DECON timeline and taint
stayed 0. A separate controlled reboot with the tracked trial armed restored
all three original file hashes, cleared trial state, and brought up GDM and
the legacy panel service on the new boot. Extended uptime, cursor rendering
and system suspend are still open.

The extended direct-output test passed another 18 off/on cycles on the
real device with the same GNOME process, unchanged boot and taint0.
Each cycle processed additional DECON work after resume. The trial
restored the original output.

### Shared DPP DMA registers

The recovery boot still reported six failed requests for the same DPP
DMA common register range. All seven channels declare that range. The
old probe tried to claim it once per channel and treated the mapping error
pointer as usable. The channel start path can access those common registers.
Proposal0032 reserves and maps the shared range once, validates each
channel's range, and propagates errors for the per-channel mappings.
It also clears the published channel pointer on probe failure and lets
devres release the allocation. The kernel33 AArch64 build and built-in
initramfs check passed with kernel32's config and identical Korean DTB.
Kernel33 is a build candidate. Runtime hardware acceptance remains open.

### Persistent GNOME direct output

Installed the persistent Mali-to-DECON configuration on the SM-G955N and
verified that boot recreated the lease. Replayed touchscreen contact events
on the actual evdev device to select the GDM owner and type the credential on
the screen keyboard. The real PAM session and direct GNOME Shell started.
This is software event replay through the touchscreen path. Digitizer
response needs separate physical acceptance.

Eight post-boot DPMS off/on cycles on the first persistent configuration
resumed with new DECON work, unchanged boot and shell, and taint 0. Nine
workload samples over 260 seconds remained active before a deliberate
redeploy. Fixed opaque fullscreen X11 clients bypassing the GNOME overlay.
After the correction and another reboot, repeated touchscreen login passed.
The fullscreen fixture reported zero empty overlay samples and 170 new
DECON timeline points. Extended operation after this correction is pending.

Full system suspend remains open. The original image masks the systemd
sleep targets. A bounded freeze test temporarily unmasked them, requested
an RTC wake and then lost both network and USB console. Host-side USB
re-enumeration did not recover the handset. The test included timer and
next-boot policy restoration. The last kernel suspend stage is unconfirmed.

The S2MPS17 parent IRQ carries the nested RTC alarm on this board. Source
review found that the late suspend callback calls enable_irq_wake() and
then disables that parent IRQ. The generic suspend-to-idle path relies
on wake-marked IRQs remaining available. Proposal0033 keeps the wake
line enabled and returns errors from wake setup. The AArch64 kernel34
build, built-in initramfs check, and comparison with kernel32's exact
config and Korean DTB passed. This is a candidate. The RTC alarm and
actual no-transport failure still need a hardware check after recovery.

### Recovered suspend failure and kernel35 staged diagnostics

After a physical restart and USB reconnect, recovered kernel32's previous
journal and Samsung last_kmsg. The journal confirms system suspend entry.
The retained buffer contains late-suspend completion, HSI2C transmit
timeouts, a noirq failure and early-device resume. It contains an S2MPS17
RTC alarm interrupt and repeated FTS touch messages waiting for PM resume.
The final panic is in Samsung's deliberate hard-reset key hook. The retained
buffer has corruption and gaps. It cannot identify the first failing
callback or prove that the alarm caused normal resume.

For the HSI2C timeout, the controller's address field selects slave 0x36
on 10970000, the MAX77865 fuel gauge address on this board. The caller
was not preserved in the buffer. Proposal0034 marks the existing ordered
battery workqueue as freezable, retaining reclaim semantics and resuming
queued jobs after thaw. Kernel35 also enables PM_DEBUG and PM_SLEEP_DEBUG
for bounded freezer/device/platform tests. The AArch64 build, built-in
initramfs and BOOT pack checks passed. The Korean DTB and external ramdisk
are byte-identical to kernel32.

Saved and verified the full kernel32 BOOT and a fresh set of seven
partitions in TWRP. Differences from the older EFS and PARAM references
were confined to eight EFS superblock bytes and an appended normal/recovery
boot-history string respectively. Kernel35 was written to BOOT only.
Protected partition hashes matched immediately before and after the write.
Kernel35 booted Ubuntu with taint 0. Its deliberate version mismatch made
the direct-output boot service fall back to the original output during
this kernel trial.

On kernel35, the five-second freeze-processes callback test returned in
5.16 seconds with errno 0, same boot and taint 0. The bounded device test
temporarily lost the host transports. After the screen became responsive
and USB reconnected, live suspend statistics showed two successes and
zero failures. The persistent journal then confirmed that the device-stage
test had completed in 5.24 seconds with errno 0, in the same boot as the
freezer test. The original timeout report reflected transport loss.

The device-stage journal contains a Broadcom DHD PCI-state warning during
suspend. During later USB recovery, the DWC3 gadget also warned on an endpoint
command and returned a run/stop timeout before the next successful
enumeration. These logs confirm two separate driver observations. The
device-stage test ends before late/noirq or actual system sleep, so the
platform stage and a timed low-power interval require separate evidence.
The full kernel32 rollback backup remains available.

A separate kernel35 bounded platform-stage test was scheduled through
verified Wi-Fi while USB was also available. Both transports stopped
responding during the test. After a physical power cycle, the previous
boot's service journal showed the start without a result. Its kernel
journal recorded suspend entry; its last entries were in ABOX runtime
power-down. The retained Samsung buffer also contained older boots and
provided no matching platform-test completion. The last printed callback
does not identify the first failing component. This test remains
unqualified. No further system-suspend test was run.

Reentered verified TWRP and restored the full known-good kernel32 BOOT
from the fresh backup. Full BOOT readback matched the backup; the
protected partitions matched their immediate pre-write hashes.

After returning to kernel32, reinstalled the default GNOME direct-output
configuration and rebooted. The boot guard regenerated the lease, all
installed hashes verified, GDM and the framebuffer service were active,
and taint was 0. System sleep and suspend targets remained masked.

Replayed touchscreen events through the actual input device and the GDM
on-screen keyboard. Normal PAM login reached GNOME and the restored
direct path reported 60 completed DECON frames. The panel was active and
taint remained 0 in this bounded check.

### ABOX power-down follow-up on the kernel35 base

The latest platform-test journal ended around ABOX runtime power-down.
Review of the driver found two lifetime defects independent of the log tail.
It cut DSP/clock power before waiting for the GIC handler, which reads the
GIC registers. It also repeated shutdown on an inactive device and called
enable outside runtime PM accounting, although a PM notifier already releases
and reacquires the runtime reference around sleep. Proposal0035 drains the
IRQ after final IPC and before power removal, guards repeated disable, and
keeps the notifier as the owner of that system transition. The recovered
journal cannot prove this was the first failing callback.

On the restored kernel32, SensorProxy and ModemManager answered service
queries. IIO exported accelerometer, gyroscope, light, geomagnetic and
step-counter devices. Bluetooth was inactive in the snapshot. WirePlumber
remained masked, and ModemManager reported no modem. Device enumeration
alone does not establish calibrated motion or pedometer accuracy. This
checkpoint also leaves dynamic screen rotation, acoustic speaker and
microphone operation, mobile data/calls, GPS and Bluetooth pairing/reconnect
open. The earlier bounded auto-brightness and two-band Wi-Fi results stand.

Kernel36 builds from kernel35 plus proposal0035. The AArch64 build and
linked initramfs check passed. The kernel35 configuration and Korean DTB
match byte for byte.

Verified a fresh full kernel32 BOOT backup and protected partition hashes
through TWRP, installed kernel36 to BOOT only, and verified readback.
Kernel36 booted with taint 0. The bounded freezer-stage test returned in
5.13 seconds with errno 0, the same boot and taint 0. Its trace shows the
ABOX GIC IRQ being disabled before the DSP is powered down, then runtime
resume, GIC initialization and DSP power-up after the test.

The next bounded platform-stage request again lost the two host
transports and USB-console response. No completion record was retrieved
in the observation window. Full system suspend remains disabled, and
the platform result must be read after the S8+ becomes accessible.

### Ubuntu-native hardware staging

The rootfs builder can stage the already verified Samsung SSP
SensorProxy backend and the scoped ALSA plugin into their normal Ubuntu
service paths. Sensor staging installs the matched backend, udev
matches, runtime recovery helpers and service override together. GNOME
uses its ordinary SensorProxy D-Bus API for orientation readings and
ambient light. Xorg runtime output rotation remains a separate task.

Speaker staging verifies the pinned Ubuntu ALSA plugin and reviewed
candidate against the build record. Both the PipeWire core and
WirePlumber must have the reviewed launcher before the installer
removes the default WirePlumber mask. The ordinary ubuntu user service
then supplies the single reviewed RDMA0 speaker PCM to GNOME Sound.
There is no microphone or extra PCM in this scope.

A disposable Ubuntu package snapshot passed both staging cases using
the actual AArch64 SSP daemon and the reviewed scoped ALSA build.
Missing audio input left the WirePlumber mask in place. This is an
offline packaging check. SSH and the S8+ USB serial console remained
unavailable, so the staged changes were not applied to the phone.

The rootfs uses NetworkManager for Wi-Fi, BlueZ for Bluetooth and
ModemManager for supported modem control. The builder now explicitly
enables ModemManager. This does not supply a Samsung modem transport,
a calibrated compass/step integration, a Bluetooth firmware load,
a GNSS data source or a microphone driver path.

### Live native services on kernel36

After reconnect, the ordinary system SensorProxy D-Bus interface returned
HasAccelerometer and HasAmbientLight true, orientation normal, and a 20 lux
reading. ModemManager was active and returned no modem despite the kernel
exporting eight rmnet interfaces. These interfaces do not provide a
ModemManager-compatible Samsung control transport.

Installed the native BlueZ ROM/H4 attachment service using the previously
observed ttySAC1 at 115200 with flow control. It sets the original address
only in the uniquely matched UART controller RAM, with EFS mounted read-only
and no recovery replay. The built-in controller appeared in BlueZ and was
powered. Enabled the unit as a Bluetooth service dependency. A matching
firmware load, pairing and reconnect are still unqualified.

The guarded WirePlumber trial in the owner GNOME session exported the normal
internal speaker sink. No physical microphone was exposed. This graph
enumeration alone did not establish actual PCM playback.

The normal Ubuntu WirePlumber/PipeWire graph linked the speaker stream, but
its default S32_LE/MMAP PCM did not advance the RDMA0 hardware pointer.
The bounded trial stopped and restored the earlier mask. Added a rule for
the exact built-in speaker sink to use 48 kHz S16 and read/write access.
With the reviewed UCM speaker gain and that rule, normal GNOME WirePlumber
and PipeWire started, the two-second playback completed, and RDMA0 moved
through 21 distinct observed hardware positions. Both engine scopes stayed
within the reviewed private ALSA module and kernel taint stayed 0. Left
the desktop services enabled. Actual audibility and microphone capture
are separate acceptance tests.

The bounded WDMA0 microphone probe initially failed to configure a backend.
The pinned ABOX graph routes SIFM0 to WDMA1. Corrected the WDMA0 diagnostic
to select UAIF0 through NSRC0, RSRC0 and RECP PIFS0. On the device it then
negotiated 48 kHz S16 capture, but returned EIO with zero captured frames
and a stationary hardware pointer. The ABOX GIC count did not advance
during the bounded read. The diagnostic restored the mixer state and
kernel taint stayed 0. Microphone remains outside the desktop PCM scope.

### Kernel36 hardware retest

The regular GNOME PipeWire speaker completed another two-second stream and
showed 21 distinct RDMA0 hardware pointer positions. Physical audibility
remains unverified. BlueZ entered discovery for eight seconds and returned to
idle without a controller error, but reported no peers in that window.
NetworkManager was associated at 5745 MHz and received all three replies from
the default gateway over the Wi-Fi interface. ModemManager listed no modem.
SensorProxy exposed the accelerometer and reported 24 lux. GNOME's standard
automatic-brightness setting was enabled during the reading.

The active microphone snapshot showed DMIC1, the codec bias and transmit
chain, UAIF0 and the WDMA0 route powered during capture. The kernel logged
both WDMA0 and UAIF0 start triggers. Reducing the period to 1024 frames,
bypassing SPUM ASRC0, using mmap and enabling automatic RECP rate selection
each left the hardware pointer at zero. The standard read returned EIO and
the mmap test timed out. Starting simultaneous silent 48 kHz stereo playback
also left capture at zero while RDMA0 advanced through 38 distinct positions.
Every trial restored the controls. The remaining failure is past ALSA route
selection. Whether samples reach the ABOX DSP and whether WDMA0 starts a
transfer are still unverified.
The kernel remained on the same boot with taint 0 during these checks.

### Kernel36 native microphone and modem diagnosis

The mounted stock Android mixer selects UAIF0 into NSRC0 for AP recording.
Its base controls route NSRC0 via SPUM ASRC1 and SIFM0 to WDMA1. With that
route and the stock codec HPF setting, a bounded native ALSA read delivered
48,000 frames with 36 distinct hardware-pointer values. Both channels carried
the same primary-microphone signal. The recorder kept samples in RAM and
restored the touched mixer controls.

The v3 private ALSA module and HiFi microphone route were installed in the
standard GNOME session. `pw-record` used the default internal source, with
48 kHz S16 interleaved read/write access, 34 distinct WDMA1 hardware-pointer
positions and 520,192 bytes captured during a bounded three-second trial.
The ordinary PipeWire speaker completed two seconds and showed 26 distinct
RDMA0 positions afterward. Successful PCM opens were confined to card 0,
device 0 playback and device 9 capture. The boot stayed unchanged and taint
stayed 0. Listening quality and microphone calibration were not measured.

The modem driver's read-only state was OFFLINE. The SIPC nodes and network
interfaces are registered before the modem boots. The stock image contains
Samsung's CP bootstrap daemon and RIL, and static inspection of the daemon
shows paths into modem boot and NV storage. No bootstrap was run. ModemManager
still needs a compatible control transport once modem boot is implemented.
See [ModemManager port detection](https://modemmanager.org/docs/modemmanager/port-and-device-detection/).

A separate nine-second BlueZ discovery trial returned 18 BLE advertising
reports at the HCI layer and restored idle discovery state. It did not
observe classic inquiry results or attempt pairing.

A 12-second native SSP trial returned 64 accelerometer, 64 gyroscope,
58 geomagnetic, seven ambient light and one step-counter record, with
increasing timestamps in each multi-record stream. The stationary step
total was zero. Restored the original sensor settings, restarted the
standard SensorProxy service and verified its accelerometer and light
properties on the same boot with taint 0.

### Kernel36 direct display boot retest

On normal boots the verified direct-output configuration passed real GDM
PAM login via replayed touchscreen events, including the on-screen keyboard.
It passed eight checked screen off/on cycles before and eight after a warm
reboot. Each cycle waited for agreement between X11 DPMS and kernel panel
runtime state, then verified new DECON work and unchanged boot and shell.
Fullscreen remained composed and kernel taint was 0 during the checks.
The active configuration was left enabled. These are display-power checks,
not whole-system suspend. Kernel logs still showed panel command failures
in earlier rapid transition tests.

### Kernel36 device suspend and Broadcom candidate

The devices-only kernel PM test returned EBUSY after 0.38 seconds. The
per-device trace identifies Broadcom PCI device 0000:01:00.0. Its
RX, control and scan wake locks were active. The diagnostic restored
`pm_test` to `none` and returned to the same boot with taint 0.

The Wi-Fi-off comparison lost USB networking and console response before
its completion record could be read. The host requested re-enumeration,
but the radio restoration and stage outcome could not be confirmed.
System sleep targets were kept masked in both comparisons.

Proposal0037 associates the PCI wiphy with its actual PCI device before
registration and cancels an outstanding scan in the wiphy suspend callback.
This orders the wireless layer's cleanup before PCI suspension. The
original bus-busy and wake-lock checks remain in force. Kernel38 built
and packed with the same configuration, DTB and external ramdisk as
kernel36. It has not been installed or qualified for runtime suspend.

### Kernel38 installation and Wi-Fi check

After the owner restarted the phone, the retained kernel36 journal
confirmed that the Wi-Fi-off devices-stage comparison had returned in
5.19 seconds with errno 0. The USB transport did not recover in that window.

In TWRP, saved the verified full kernel36 BOOT and protected-partition
backups. Wrote kernel38 to BOOT only and verified its readback and all
protected-partition hashes. Ubuntu booted kernel38 with taint 0. The live
wireless device's parent was the expected PCIe endpoint 0000:01:00.0.
Wi-Fi associated at 5745 MHz on boot and again after an explicit connection
disconnect/reconnect. Both checks received three gateway replies out of
three and completed Wi-Fi-bound HTTPS with HTTP 200.

The connected devices-only PM test on kernel38 then lost USB SSH, USB
console and the known Wi-Fi route. Mac-side USB re-enumeration succeeded
at the port but did not restore the session. No matching PM return record
was available through those transports. System sleep targets stayed
masked and no full-system sleep cycle was attempted. A recovered journal
is required to distinguish a PM callback hang from a transport-only failure.

The owner reported an interactive power menu before restarting. The
recovered journal confirmed the connected devices phase returned in
5.29 seconds with errno 0. The wireless child ran before its PCIe parent
at suspend and after it at resume. The PCI core still warned that the
driver cleared its state-saved indicator. The host transports did not
reconnect in the original observation window.

The subsequent platform phase rebooted the handset. The matching retained
kernel38 trace recorded a fatal write fault in `klist_next`, reached through
`device_for_each_child` and `__device_suspend_noirq`. The printed relocation
offset matches those three frames in the local kernel38 symbol map. The
fault destination resolves within a kernel function. The preceding trace
reports actual suspend operating points of 208 MHz MIF and 107 MHz INT.
The corruption site does not identify the writer.

Proposal0038 compares the runtime-stable 421 MHz MIF and 178 MHz INT pair
through suspend. A DTB comparison verified exactly two changed suspend
fields for the Korean revision 10 board. The kernel binary, config and
external ramdisk match the original kernel38 build byte for byte.

Wrote the comparison image to BOOT after backing up the exact original
kernel38 BOOT. Verified BOOT readback and protected-partition hashes, then
read both edited properties from the running device tree. The PCI parent
also made predictable interface naming rename the primary Wi-Fi device on
some boots. The existing autoconnect profile required wlan0. Installed a
matching systemd link rule for this PCI device and driver. After a normal
reboot the interface stayed wlan0 and NetworkManager reconnected without
editing the saved profile.

With the comparison image, two connected platform requests and one
disassociated request returned EBUSY before late suspend. Broadcom reported
different active PM, RX/TX-flush and control wake locks. All three requests
returned to the same boot and verified Wi-Fi gateway traffic. Those attempts
did not reach the earlier fatal noirq point.

With the radio temporarily off, another comparison request returned EBUSY
after 3.23 seconds on the same boot. The on-device recovery re-enabled
Wi-Fi and verified gateway reachability. Taint 512 was reported after
the test. Subsequent USB and Wi-Fi SSH attempts did not retrieve the
matching kernel trace, so the callback and source of the warning still
require verification. Full suspend and RTC resume remain untested.

### Broadcom deferred PM work and retained panic decoding

The `pm-1` wake-lock report identified queued Broadcom station power-management
work as one blocker. Proposal0039 cancels that work from the existing wireless
suspend callback when WoWLAN is absent. Cancellation releases the corresponding
wake lock only if it removed the queued work. Already-running work still releases
its own lock. PCIe checks continue to protect active RX, TX and control work.

Kernel39 compiled and packed successfully. Its kernel configuration, packaged
DTB and external ramdisk match the kernel38 operating-point comparison image.
The device was unreachable over USB and Wi-Fi during this build, so kernel39
has no installation, reconnection or suspend results. The change does not
establish the source of the kernel38 noirq corruption.

The panic decoder identified the original kernel38 boot record after ignoring
the copied banner printed by Samsung `sec_debug` during the panic. The exact
kernel38 build verified the relocation from the reported boot offset and the
matching PC/LR pair. The retained diagnostic and decoded report stay local.

### Live kernel39 and voltage-policy suspend comparison

USB reconnection allowed retrieval of the full kernel38 OPP comparison log.
In the radio-off trial, the fuel-gauge VCELL read hit two Exynos HSI2C transfer
timeouts after late suspend completed. The PM core aborted the noirq phase,
and the subsequent resume logged a DWC3 gadget warning while processing a
USB endpoint completion with an empty request queue. The log does not identify
which wake source caused the abort or how the USB completion lost its request.

Installed kernel39 from verified SM-G955N TWRP after backing up the kernel38
OPP BOOT and protected partitions. Verified BOOT readback and unchanged
protected hashes, then verified a new boot running build 39 over USB SSH.
On 5745 MHz, automatic association and explicit reconnection each returned
three gateway replies and interface-bound HTTPS 200 on the same boot without
taint. The connected devices test returned EBUSY within 0.13 seconds. Broadcom
reported `pm-0` and `txfl-1`, with no other listed wake lock. The on-device
radio-off platform test returned EBUSY within 0.26 seconds on the same boot,
then re-enabled Wi-Fi and reached its gateway with taint still zero. USB and
Wi-Fi SSH subsequently stopped responding, so no matching callback trace was
retrieved for that radio-off attempt. Neither test qualified full suspend.

The vendor `vol_dvfs_kthread` independently calls the fuel gauge, bypassing
the already freezable battery workqueue. Proposal0040 makes that kthread join
the freezer before device interrupts stop, preserving low-voltage policy
and normal polling outside suspend. Kernel40 compiled and packed with the
same config, DTB and external ramdisk as kernel39. The kernel40 change has
no live evidence yet.

### Live kernel40 and FTS suspend wake

Installed kernel40 with a verified backup and BOOT-only readback. Automatic
association and explicit reconnection at 5745 MHz each received three gateway
replies and Wi-Fi-bound HTTPS 200 on the same boot. Initial taint was zero.

The radio-off platform test returned EBUSY in 3.25 seconds, recovered the
Wi-Fi gateway on the same boot and still had zero taint. The matching on-device
capture identified `fts_touch` as the first wake IRQ. The FTS handler timed
out waiting for its PM resume callback during the noirq abort. The saved
trace contains no HSI2C or VCELL timeouts in that trial. The live input device
remained disabled after the attempted transition.

Proposal0041 opts the Korean revision 10 FTS device into system sleep without
mutating input-core user counts. Touch wake defaults off through the standard
wakeup control, and active input users get the controller restored on resume.
The candidate's config and ramdisk match kernel40 byte for byte. The decoded
DTB adds only the FTS desktop-suspend property.

Kernel41 was installed after taking and verifying a current kernel40 BOOT
backup. Protected partition hashes remained unchanged. A new boot verified
kernel41, GDM, zero taint and the disabled default FTS wake policy over SSH.
The radio-off platform test completed all device, late and noirq phases in
5.34 seconds and returned successfully to the same boot. NetworkManager
restored Wi-Fi and gateway traffic, with zero taint. The FTS input device
was still enabled and no FTS wake or VCELL timeout appeared in the captured
interval. PCI core still reported power-state warnings for both the Exynos
Wi-Fi root port and its endpoint during noirq resume.

The real `mem` test was scheduled with an RTC alarm and a persistent on-device
report. After the alarm window, neither the USB serial console nor SSH over USB
or the captured Wi-Fi address returned a completion record. A targeted USB
re-enumeration did not restore access. The exact sleep or resume failure point
and RTC delivery are unverified until the retained record can be retrieved.
The normal systemd suspend targets remain masked pending this validation.

### Kernel42 Exynos WLAN PCI sleep ownership

The kernel41 platform test logged D3 warnings for both the root port and the
Broadcom endpoint during noirq resume. The Exynos host backs up and restores
root-port configuration when it powers the link back on. Broadcom restores
the endpoint in its regular resume callback. The PCI core's earlier noirq
restore attempted configuration access between those operations, while the
host was off.

Proposal0042 makes the Korean revision 10 WLAN PCIe host report configuration
availability from its existing link state during system sleep. The PCI core
defers the generic configuration accesses while that host is down. The
regular driver callbacks remain responsible for restoring power and config.
Other PCI hosts retain the default policy.

The ARM64 kernel42 build and boot image passed the build checks. The kernel
configuration and external ramdisk match kernel41. A decoded DTB comparison
found only the opt-in property on Exynos WLAN PCIe channel 0. The Linux host
test suite passed all 102 tests. USB, Wi-Fi and TWRP were unreachable, so
kernel42 remains uninstalled. Live PCIe warning, Wi-Fi reconnection and RTC
resume results are pending, as is the retained record of kernel41 real sleep.

### Recovered kernel41 deep-sleep record and live kernel42

After the operator's forced restart, the kernel41 on-device report contained
only the entry record with a programmed RTC alarm. The matching retained
kernel log reached the end of noirq suspend, offlined the secondary CPUs and
entered the Exynos SYS_SLEEP syscore configuration. It reports a DPU power
domain shutdown error before that point. The segment ends without a resume
record, followed by the bootloader's pin-reset report. An earlier, different
RTC alarm fired while the phone was awake. Delivery of the full-test alarm
and return from the platform sleep instruction are still unverified.

Installed kernel42 from TWRP after backing up and verifying the kernel41 BOOT
and protected partitions, then verified a new kernel42 boot over SSH. The
forced restart had preserved the previous test's software radio-off state.
Restored Wi-Fi and verified 5745 MHz association and manual reconnect, each
with three gateway replies and interface-bound HTTPS 200. The radio-off
platform diagnostic returned successfully on the same boot in 5.32 seconds,
explicitly reconnected Wi-Fi and passed gateway traffic with zero taint.
The matching live trace completed device, late and noirq phases with both
previous PCI D3 warnings absent. GDM remained active and the touchscreen
input device was enabled. The later `mem` diagnostic limited to `pm_test
core` was armed, but did not yield a visible record over USB or Wi-Fi.

### Kernel43 noirq power-domain failure recovery

The generic power-domain noirq callback discarded the hardware power-off
error, recorded the domain as powered off and allowed the system sleep to
continue. Proposal0043 returns the error to the PM core, preserves the
failed domain state and restores the current device before earlier devices
unwind. When a parent power-off fails, the unwind restores the child and
its parent usage counts. This prevents proceeding after a noirq power-off
failure. The cause of the original DPU refusal still requires live traces.

Kernel43 built and packed with kernel42's configuration, DTB and external
ramdisk. The Linux suite passed all 102 tests. USB re-enumeration did not
restore a management path after the kernel42 core trial, so kernel43 has
no device installation or resume record at this checkpoint.

### Exynos syscore early-wake sequencing

The kernel42 core diagnostic can bypass the platform `enter` callback and
still invoke syscore resume. The previous Exynos code left the early-wake
flag at its previous value until the PSCI call returned. A skipped entry
could therefore use the normal post-sleep sequence even though system
sleep never occurred. VTS state was also queried again during restore, so
it could select a mode different from the one prepared.

Proposal0044 initializes each attempt for early unwind, records the chosen
mode once, and keeps the normal firmware result when actual entry returns.
It propagates Exynos preparation errors and records preparation, firmware
and restore boundaries for retained diagnostics. This is a source-level
finding. The kernel42 core hang still has no recovered device record and
the RTC wake path has not been qualified.

Kernel44 compiled and packed with kernel43's configuration, DTB and external
ramdisk. The Linux host test suite passed all 102 tests. The target remained
unreachable over USB, Wi-Fi and TWRP. Neither kernel43 nor kernel44 was
installed or exercised on the device in this checkpoint.

### Recovered kernel42 core diagnostic

The forced restart made the matching kernel42 retained log and its synced
entry record accessible. The diagnostic reached noirq completion, secondary
CPU offlining and Exynos SYS_SLEEP preparation. The `pm_test core` wait
marker confirms it bypassed firmware sleep. The following Samsung pinctrl
resume entry logged a successful return from its firmware call. The retained
segment ends without a system resume or userspace completion record.
The recovery log establishes that this failure occurred without an RTC alarm
or platform sleep entry. It does not yet identify the exact callback at which
all execution stopped.

Installed kernel43 from verified TWRP and verified BOOT and protected
partition readback before the new boot. With `mem` limited to `pm_test
platform`, the same boot returned in 5.31 seconds, restored Wi-Fi gateway
traffic and retained the enabled touchscreen and active GDM with zero taint.
The DPU shutdown refusal did not recur in this bounded test, so this pass
does not exercise the new power-domain failure branch.

Installed kernel44 after TWRP backed up and verified the exact kernel43 BOOT
and protected partitions. BOOT readback matched and SSH identified a new
boot running kernel44.

With Wi-Fi temporarily disabled, kernel44 entered actual suspend-to-idle
(`freeze`, `pm_test` disabled) and returned on the same boot after 27.79
seconds. The first wake IRQ was the S2MPS17 parent, and the retained trace
logged the RTC alarm handler at that wake. Wi-Fi re-associated and passed
traffic to its gateway. GDM was active, touchscreen input remained enabled
and kernel taint remained zero. This verifies one RTC wake from suspend-to-idle.

The subsequent `mem` test limited to `pm_test core` was armed with extra
syscore logging. It did not return a readable completion record over USB or
Wi-Fi. The retained log must be recovered before attributing this failure to
pinctrl, Exynos restore or a later callback. The normal desktop sleep targets
remain masked while the core path is unresolved.

### Recovered kernel44 failure and kernel45 comparison

The forced reboot recovered the kernel44 core test entry and its retained
kernel log. This attempt aborted during noirq after an Exynos DPU0 power-off
failure. It reached noirq resume completion and began early device resume.
The retained segment ends before system resume completes and contains no
Exynos syscore restore marker. This test therefore did not exercise the
kernel44 syscore fix. The exact later callback that stopped the unwind is
unverified because the tail of the retained log is damaged.

The Exynos local power-off routine could leave a changed power request
when its hardware wait failed. Generic PM still treated the domain as
active, so there was no hardware power-on in that rollback. Proposal0045
uses the existing local enable and saved-register restore before returning
the original error. The build also includes proposal0036 and its explicit
SM-G955N opt-in. The forced restart booted into charger mode with GDM active,
and kernel44 declined to bind the touchscreen. Kernel45 keeps the same
DTB and ramdisk and adds only the charger touch argument to kernel config.
All 102 Linux tests passed.

Installed kernel45 from verified TWRP with the kernel44 BOOT backed up and
readback and protected hashes checked. A new normal-mode boot verified the
charger touch opt-in, bound FTS input, active GDM and zero kernel taint.
This boot did not exercise the charger-mode exception.

The first two attempted RTC suspend-to-idle runs returned EBUSY before
noirq. With Wi-Fi associated, DHD reported active RX, control and event
wake locks. After disconnecting only the managed `wlan0` link, control
and event locks still blocked entry. Both attempts returned to the same
boot and passed Wi-Fi gateway traffic, with touchscreen still enabled.

Putting NetworkManager itself into temporary sleep also left RX and TX-flush
wake locks active at PCI suspend entry. The request returned EBUSY and the
original Wi-Fi connection recovered. These three cases do not qualify the
ordinary GNOME suspend action while Wi-Fi is enabled.

The radio-off `mem` core diagnostic completed on the same kernel45 boot.
Its retained log shows Exynos mode 8 preparation and early-wake restore,
with no platform sleep entry. Wi-Fi reconnected and passed gateway traffic.
The touchscreen was still enabled, GDM was active and taint remained zero.
This was the first observed successful core test in this comparison series.

A subsequent real `mem` test with Wi-Fi temporarily off and RTC wake
scheduled did not return a completion record over USB or either known
Wi-Fi address after the alarm window. The USB port re-enumeration request
was accepted but did not restore access. The retained record must be
recovered to distinguish an entry failure from a wake or resume failure.
Deep suspend and default GNOME sleep remain unqualified.

### Kernel46 Broadcom system-suspend work drain

The kernel45 connected association, interface disconnect and NetworkManager
sleep comparisons all stopped in the ordinary DHD PCI suspend callback,
before the noirq or Exynos platform paths. In the NetworkManager case the
PCI callback returned EBUSY in 19 microseconds with active RX and TX-flush
holds. Thus the radio's system-sleep preparation still needs to cope with
in-flight work even after the desktop asks NetworkManager to sleep.

Proposal0046 waits no longer than the existing 1500 ms DHD event timeout
before taking the bus lock and starting the suspend transition. It polls
without clearing any wake lock. The existing wake-lock check, bus-idle
check and firmware D3 handshake still decide whether suspend can proceed.
The runtime PM path keeps its current behavior. This is a separate test
candidate from the Exynos deep-sleep wake path.

Kernel46 compiled and packed with the same configuration, DTB and ramdisk
as kernel45. The Linux test suite passed all 102 tests. USB, Wi-Fi and TWRP
remained unreachable, so kernel46 has no installation or live suspend
result. The retained log from the previous kernel45 real `mem` test has
not been recovered.

### Recovered kernel45 deep trial and live kernel46

The forced restart exposed the kernel45 real `mem` test entry record and
its programmed RTC alarm. The retained log reports DPU0 power-off timeout
and repeated RCU stalls before noirq completed. It contains no matching
Exynos platform sleep entry or return. This failure cannot be attributed
to RTC wake delivery or PSCI resume because the test stopped earlier.

Installed kernel46 with a verified kernel45 BOOT backup and verified BOOT
and protected partition readback. With Wi-Fi connected soon after enabling
the radio, the kernel waited about 1.5 seconds. DHD RX, control, event and
TX-flush holds cleared, then the station PM hold alone blocked entry. The
matching live `iw` output showed WoWLAN enabled. The driver had excluded
WoWLAN sessions from its pending station work cancellation.

After the connection settled, kernel46 actually entered `freeze` with
Wi-Fi connected and returned on the same boot after 34.42 seconds. The
S2MPS17 wake IRQ and RTC alarm handler matched the programmed wake. Wi-Fi
passed gateway traffic and GDM and touchscreen input remained active.
Kernel taint was zero. Default GNOME sleep remained gated.

Proposal0047 pauses the deferred station PM timer across the wiphy system
suspend callback, including when WoWLAN is configured. It preserves the
requested delay and re-arms deferred work on resume. The firmware wake
configuration and other DHD wake checks stay in place. Kernel47 compiled
with kernel46's config, DTB and external ramdisk. All 102 Linux tests passed.

Installed kernel47 with a verified kernel46 BOOT backup and BOOT-only
readback, then verified a new boot. Immediately after a managed Wi-Fi
reconnect, suspend-to-idle entered and returned without EBUSY. It stayed
asleep for only 0.56 seconds because the Broadcom host-wake IRQ arrived
before the RTC alarm. The same boot retained Wi-Fi traffic and touch.

A bounded standard systemd suspend trial also used `freeze` and returned
within 0.96 seconds. The RTC alarm interrupt occurred over 23 seconds after
that exit while the device was awake. Checking that event's ordering avoids
counting the alarm as the wake source. Restored and verified both masks.

Proposal0048 zero-initializes the stock WoWLAN default structure. The old
allocation explicitly assigned four flags and left `any`, `magic_pkt` and
`rfkill_release` uninitialized. Those unspecified flags had been reported
as enabled by `iw`. Kernel48 compiled and packed with kernel47's config,
DTB and external ramdisk. Its wake timing needs a separate device test.

Installed and verified kernel48 after backing up kernel47 BOOT. With no
user configuration change, `iw` showed only the four explicitly initialized
WoWLAN triggers. The first associated suspend-to-idle test entered
successfully but returned in 0.59 seconds on the Broadcom host-wake IRQ
before its RTC alarm. Wi-Fi, GDM and touch remained accessible, and kernel
taint was zero. Initializing the trigger fields corrected their reported
state but did not prevent that host-wake event. All 102 Linux tests passed.

A second associated kernel48 RTC trial was started after the connection
settled. USB still enumerated initially, but neither USB SSH nor Wi-Fi
returned a completion record after the alarm window. The retained log is
pending. The Broadcom out-of-band IRQ is separately armed by the vendor
driver, so the corrected cfg80211 trigger display alone cannot establish
the cause of host wake or reliable RTC recovery. Both desktop sleep targets
were restored to masked after the earlier standard systemd trial.

### Kernel49 separates WLAN system wake from the runtime IRQ

The vendor WLAN driver called `enable_irq_wake` at host IRQ registration,
independently of the WLAN system sleep wakeup setting. The kernel48 first
trial shows that this separate host IRQ can wake the phone even after
uninitialized cfg80211 trigger flags are removed.

Proposal0049 opts the Korean revision 10 image into the Linux PCI device
wakeup control. WLAN system wake defaults off. If enabled on the device,
the driver uses the kernel wake-IRQ framework for that sleep attempt and
clears its association during completion. The endpoint's PCI PME request
follows the same policy during system sleep. Runtime IRQ delivery and the
separate power-button and RTC paths retain their existing wiring.

Kernel49 compiled and packed. The configuration and ramdisk match kernel48
and the decoded DTB adds only the board wake opt-in property. All 102 Linux
tests passed. The enumerated kernel48 USB serial console gave no response,
SSH and recovery remained unreachable, and USB re-enumeration did not
restore console access. Kernel49 installation and hardware validation
remain pending, including RTC sleep and opt-in WLAN wake.

### Recovered kernel48 shallow failure and DPU0 retention comparison

The manual restart recovered the same kernel48 shallow-sleep attempt that
lost both management paths. Its synced record contains the programmed RTC
alarm and no return event. The journal confirms the test entry. In the
retained kernel log, DPU0 timed out during noirq power-off and CPU stalls
followed. This is the same hardware transition that blocked kernel45 `mem`.
The evidence places this shallow failure before any RTC wake.

Proposal0050 retains this one board-specific display power domain during
synchronous system-device suspend. It leaves the domain accounted as on,
so a parent domain does not lose an active dependency. Device suspend and
resume callbacks still run and normal runtime power-off is unchanged.
This comparison carries a potential sleep-power cost. It does not qualify
full SoC sleep.

Kernel49 was installed after the restart with verified BOOT and protected
partition readback. The running PCI WLAN wake setting was disabled and RTC
wake enabled. The associated device-only diagnostic completed in 6.21
seconds without reboot. Wi-Fi gateway traffic, GDM and touch recovered and
kernel taint remained zero. That bounded test stops before DPU0 noirq.

Kernel50 compiled and packed with the kernel49 configuration and ramdisk.
Decoded DTBs differ only by the DPU0 system-sleep retention property.
All 102 Linux host tests passed.

Installed kernel50 after verifying the kernel49 BOOT backup and protected
partition readback. With WLAN connected and its system wake disabled, a
raw `freeze` test resumed on the RTC alarm after 30.20 seconds. The same
boot recovered WLAN gateway traffic and touchscreen input with active GDM
and taint zero. The standard systemd path then completed a 24.71 second
RTC wake using a temporary `SuspendState=freeze` setting. Both RTC events
occurred inside the corresponding kernel suspend intervals.

The live handset now has the tracked suspend-to-idle configuration in
`/etc/systemd/sleep.conf.d` and the matched device-tree guard in
`/etc/systemd/system/systemd-suspend.service.d`. This limits normal GNOME
suspend to the verified `freeze` path. The service's entry guard requires
both the board WLAN wake policy and the DPU0 retention property. The
temporary validation config and boot recovery unit have been removed.
The rootfs builder's sleep masks remain the initial baseline for unpaired
images.

A repeat using the installed systemd configuration completed in 24.38
seconds. The same kernel50 boot remained active, the RTC interrupt preceded
kernel suspend exit, and systemd finished its suspend service successfully.
Full `mem`, standby battery draw and physical power-key wake have not been
qualified under this configuration.

A controlled reboot verified the persistent settings, logind `CanSuspend`,
GDM, touch and WLAN gateway traffic on the new kernel50 boot. The host
initially lost management access during the next standard suspend request.
On USB recovery, the current boot's journal showed the RTC interrupt inside
the 24.66-second suspend interval and successful systemd suspend completion.
The handset remained on that boot. SSH to the handset's current WLAN
address succeeded using the pinned USB host key. The targets were remasked
for subsequent bounded tests.

A second post-reboot standard suspend trial was scheduled and collected
entirely through WLAN SSH, with the targets temporarily unmasked. After
24.22 seconds, the RTC woke the same boot and WLAN SSH reconnected with the
same pinned key. No new kernel warning appeared in the suspend interval.
Taint was 512 both before and after the test: the recovered journal shows
a DWC3 endpoint command warning followed by a gadget run/stop timeout on
a USB cable detach, over four minutes after the first post-reboot RTC
wake. The USB detach path needs separate validation.

A two-minute standard suspend trial through WLAN SSH repeated that result.
The RTC woke the same boot after 120.22 seconds, systemd completed the
operation, and the existing GNOME Shell process and kernel taint were
unchanged. No new warning appeared in the suspend interval. GDM was
active, the touchscreen input remained enabled, and three WLAN gateway
probes received replies. The timed cleanup restored both sleep target
masks and removed the temporary boot recovery unit. Enabling daily
desktop suspend still requires testing physical wake and screen recovery
without a scheduled RTC alarm. Deep sleep and battery draw remain open.

The SSH collector also verified fallback on the handset using a deliberately
unreachable primary address and its current WLAN address. Both probes use the
same pinned key and the capture checks the device model and kernel identity
before collecting logs.

### Manual GNOME suspend enabled on kernel50

The running system initially advertised `CanSuspend=no` because both
systemd targets were masked. USB SSH was unavailable, so configuration
and qualification ran over authenticated WLAN SSH. Installed GNOME
desktop and greeter defaults that leave idle suspend off on both AC and
battery. Enabled the two systemd targets after checking the running
kernel properties, the installed suspend policy and the GPIO-key and
RTC wake settings. The installed policy still uses `freeze`.

The standard logind `Suspend` request finished after a 33.26-second RTC
wake. The same boot and active seat returned with Mutter reporting
normal display power, a powered panel with positive backlight, active
touch input, and three successful WLAN gateway probes. The kernel
reported no new warning in the suspend interval, and the existing
USB-detach taint remained unchanged. The test rollback units were then
removed and the manual suspend targets were left available.

The live desktop and greeter previously used GNOME's interactive
power-button action. The installed profile now uses `nothing` so GNOME
does not open a shutdown dialog when it sees the button. Verified the
effective values in both profiles and polkit authorization for the
active GNOME Shell process. The kernel GPIO device still reports wake
enabled. A repeat with the final policy resumed on RTC after 45.68
seconds with the same boot and seat, active panel, touch and WLAN,
and no new warning in the suspend interval. Physical-button wake and
deep sleep are still unverified.

### Suspend console and Bluetooth UART

The owner saw the framebuffer console during a later sleep comparison
and confirmed that the normal screen returned. The system remained on the
same boot with the active X11 session back on tty2. The driver registers
a framebuffer that requires VT switching, so the PM core temporarily
uses tty63 and redirects kernel messages there.

The sleep hook clears that reserved VT before suspend, limits console
output during the switch, restores the prior level after resume, and
records the first kernel-reported IRQ. It preserves the kernel ring
buffer. A WLAN-managed repeat with the hook showed normal panel power
and the same desktop seat after a 35.05-second RTC wake. The wake record
identified the S2MPS17 IRQ and the kernel journal contained the RTC
handler inside the interval. A direct VT read revealed that the first
version had skipped the pre-suspend clear because the sysctl could not
be read byte by byte. Reading it with awk let the hook lower the console
level and clear all 7,714 nonblank console characters in the direct check.
Physical-button wake has no matching record yet.

Both `could not set bt sleep pins` and `could not set bt default pins`
are reproducible in the UART callback. Proposal0051 adds the missing
states to the Korean board DT, using the existing Bluetooth sleep pins
and the same active mapping as `default`. Its DTB compiled and packed
with the exact kernel50 Image, configuration and external ramdisk. The
decoded DT comparison confirmed only the Bluetooth UART states and their
phandle assignments changed. This candidate is uninstalled.

The kernel50 `mem` `core` diagnostic completed on the same boot and
with unchanged taint. It passed DPU0 noirq, took secondary CPUs offline,
prepared Exynos mode 8, and ran the mode 8 early-wake restore. The
five-second core test skipped the actual firmware sleep entry.

Kernel50 also completed a direct `mem` request with an RTC alarm. The
kernel logged a 42.62-second interval, mode 8 restore with
`early wake: 0`, and the RTC alarm handler before suspend exit.
The request returned zero on the same boot and WLAN SSH recovered.

A separate standard logind test reset the runtime `SuspendState` list
before selecting `mem`. It recorded real PSCI entry and normal mode 8
restore after a 46.58-second UTC interval. Logind completed, the same
desktop seat and panel recovered, the touch input was enabled, and three
WLAN gateway probes passed. The temporary deep setting was removed and
the live manual default returned to `freeze`.

With the corrected console hook, another standard `mem` request
resumed on RTC after 30.92 seconds. The reserved VT was blank on direct
readback after the actual sleep cycle, and the original console level
was restored. The same boot, panel, seat, touchscreen input and WLAN
traffic were verified again. The manual default is `freeze` and
automatic suspend remains off pending physical-button testing.

### Power key wakes the active GNOME display

When the owner reported a black screen after pressing the power key,
kernel50 was reachable over WLAN and the hardware KEY_POWER interrupt
was counting events. The journal showed no new system suspend. Both
logind and GNOME had their power-key actions disabled to avoid opening
the shutdown dialog. There was no explicit display-wake action on the
ordinary GNOME path.

Installed and enabled the SM-G955N power-key service. It listens to the
same GPIO input as the desktop, selects the local graphical session,
and issues the display wake request with that user's privileges. The
Mutter property alone did not drive the native X11 framebuffer's
DPMS state. The X11 implementation now uses the active X server's
DPMS path. The Wayland fallback is unqualified on this device.

Three live X11 cycles forced DPMS off and confirmed DECON runtime
suspend, then injected a press and release into the real GPIO input
device's evdev stream. Each cycle returned to DPMS on and active DECON,
with a service acknowledgement, the same boot and an unchanged GNOME
lock state. This exercises the wake service and panel after display
blanking. A hardware IRQ issued while Linux is suspended is a separate
test.

The guarded system suspend resumed on its 105.70-second RTC fallback.
The same boot recovered tty2, active DECON, GDM and WLAN. The captured
wake IRQ came from the PMIC and the RTC alarm handler ran in the
interval. It provides no physical-button wake evidence.

The hook now also queues a delayed display wake for a kernel-reported
`gpio-keys: KEY_POWER` wake IRQ. This covers a brief press released
before GPIO input debouncing can report it to the resumed desktop.
A hook fixture confirmed dispatch for KEY_POWER and no dispatch for
the RTC's PMIC IRQ. The scheduled display action completed on the
live X11 session.

### Power key toggles display power

The owner confirmed that the original wake-only action left a lit
screen on. On the handset, a GPIO power event also wakes X11 DPMS
with the key service stopped. The toggle therefore records the panel's
power state before that event and blanks on release, after X11 handles
the key. The service treats a press during suspend or near resume as
a wake request.

On the running kernel50 handset, injected power-key presses and releases
on the GPIO evdev stream completed three active → suspended → active
DECON cycles. DPMS agreed with the hardware state and the GNOME lock
state was unchanged. A separate X11 blank followed by a key press
also returned the panel to active.

An on-device test scheduled a normal GNOME suspend with an RTC alarm,
then injected the first power press inside the recorded resume window.
The panel stayed active, the GNOME lock state was unchanged, and the
test returned on the same boot. The wake IRQ was RTC. A physical key
wake from system suspend remains unverified.

### Short-press suspend and long-press shutdown confirmation

On the X11 kernel50 handset, an evdev long press mapped the Power Off
confirmation window while the key was held. Releasing the key kept the
window open without requesting suspend. Closing the test window kept the
same boot. The dialog defaults to Cancel and has no countdown. It is
shown within the GNOME session, so a locked session must be unlocked to
interact with it. The test did not activate Power Off.

A separate injected short press on the active panel entered actual
systemd suspend. The programmed RTC alarm woke the same boot and a key
event in the resume window kept the panel active without starting a new
suspend. Kernel taint remained unchanged. A physical-button wake from
system suspend remains unverified.

With only the display blanked, a short press woke DECON and X11 DPMS
without starting the system suspend service.

### Kernel50 direct-output restoration

The live owner session loaded Mali-G71 and Exynos gralloc while its
direct-output environment and saved state were absent. A cold boot
provided a clear-taint baseline. The checked controller now recognizes
the running image's exact linked ELF notes and installs the previously
tested v6 direct module for ordinary GNOME logins.

After the normal PAM login the same image logged final GNOME frame
retirement without CPU pixel transfer and held the panel lease. In
three synthetic drags, mean whole-machine CPU decreased from 17.00%
to 10.91%, and median window-position update intervals decreased from
501–519 ms to 33 ms. These are synthetic input and geometry measurements.
Application buffer copies and optical panel FPS are separate.

Two DPMS cycles resumed the same GNOME shell with 176 and 177 DECON
retirements after wake. The fullscreen shape test retained its overlay
with zero hidden samples. USB reconnection introduced the known DWC3
warning bit before these graphics tests; it stayed unchanged. The legacy
overlay-image pixel fixture failed against direct scanout and cannot be
used to certify its panel pixels.

One system-suspend comparison returned the same kernel boot but GNOME
exited with bridge status 33 and systemd restarted it. A diagnostic
rebuild added stderr messages at the existing fence-failure exits without
changing wait behavior. The next RTC comparison kept the same GNOME
process. Its later panel-off state was consistent with the lock screen.
The original reviewed v6 module was restored and its installed hashes
rechecked. The intermittent fence exit remains unresolved, so direct
output with system suspend is still under qualification.

### DRM/KMS/PRIME integration development

Kernel52 registered the new primary-panel DRM card with PRIME import/export,
GEM, a fixed DSI mode, AddFB2 and asynchronous page flips. Its isolated fixture
presented 90 buffers through the real DECON update/completion path and restored
fbdev without kernel taint. The fixture CPU-filled its test patterns once;
production GNOME imports buffers rendered by Mali and never maps their pixels.

Xorg's unused platform-device probe initially kept DRM master through logind.
The bridge-specific udev rule separates this display-only card from that probe
while keeping fbdev, touch and authentication on seat0. A second failure was
an unnecessary root-only SetMaster request from a file already made master by
open; the presenter now checks its existing master status first.

The ordinary GNOME session then mapped Mali-G71, owned the DRM card and logged
60 real page-event retirements. Same-boot kernel52 synthetic drag trials gave:

| Measurement | X11 CPU copy | DRM/KMS/PRIME |
| --- | ---: | ---: |
| Whole-device CPU busy, mean of three trials | 15.64% | 12.90% |
| Trial median window-update gaps | 499.5 / 501 / 501 ms | 33 / 49.5 / 17 ms |
| Observed position changes out of 180 requests | 7 / 6 / 6 | 85 / 71 / 107 |

These are synthetic input/window geometry measurements, not optical FPS or
physical finger latency. They do not compare KMS against HWC or the older
zero-copy Samsung-ioctl route. Both production direct routes avoid a CPU copy
of GNOME's final composition; individual apps can still copy or render on CPU.

Five kernel52 DPMS cycles kept the same shell/boot and clear taint. System
suspend exposed an accepted flip reaching the worker after fbcon blanked the
panel, returning EHOSTDOWN and restarting GNOME. Kernel53 retains that buffer
and its event until real post-unblank scanout, publishes native power through
standard connector DPMS, and cancels deferred events before file destruction.

The next RTC trial exposed the userspace deadline spanning suspend-to-idle.
The presenter now checks already-readable events even at an expired deadline,
pauses while DPMS is off, and allows one bounded extra interval after a large
scheduler/suspend delay. It still requires a real completion event; a repeated
powered timeout fails. After that repair a 23.44-second RTC suspend preserved
the same kernel and GNOME. Real PAM unlock followed by a motion fixture retired
93 additional frames. The locked screen had correctly hidden the earlier
behind-lock fixture, so that zero-progress sample was not a valid drag test.

Kernel54 also records temporary panel blanking under the DECON state lock as
EAGAIN, closing the race where unblank completes before the worker sees the
return. The callback fixture verifies this case, off-panel retention, actual
completion, close cancellation and failure accounting. The real presenter
fixture verifies DMA-BUF identity caching, bounded eviction, off-panel waiting,
a single resume grace interval and failure after repeated delayed timeouts.

Kernel54 booted through verified BOOT-only replacement with protected partition
hashes unchanged. Its existing default files, runtime lease and ABI1.1 probe
survived the kernel update without adding a kernel54 hash allowlist. Injected
real touchscreen events selected the account, focused the password field,
opened the OSK numeric layer and authenticated through GDM/PAM. The owner GNOME
opened the DRM card and loaded Mali with no swrast mapping; kernel taint was 0.
Physical finger latency and optical display inspection remain separate checks.


Final kernel54 same-boot A/B kept the same application session while reloading
only GNOME Shell and switching its output activation variables. CPU-copy drag
CPU busy averaged 15.71%, with trial median geometry gaps 499/333/501 ms and
8/8/8 position changes. KMS averaged 14.34%, with gaps 34/33/34 ms and
70/102/74 changes. The saved default files/hashes were unchanged and KMS
activation was restored. Both routes used Mali rendering. The earlier USB
warning bit 512 was present before this comparison and did not change.

Kernel54 passed another five DPMS cycles in the same boot/shell with taint0,
retiring 101–130 additional frames after each wake. Its RTC suspend lasted
17.90 seconds and the same GNOME process subsequently retired 123 frames.
The USB/network transports were temporarily unreachable and required recovery;
this was not evidence of a kernel or GNOME reboot. Recovered logs placed the
RTC wake and suspend exit around uptime161s, with the DWC3 warning only around
uptime386s during the later USB recovery. USB recovery remains a separate
stability limitation; these results do not certify all kernel logs as clean.

A fresh export of the pinned kernel source built successfully using the
versioned full KMS/stability command. Its configuration and compiled board DTB
matched the installed kernel54 build, and recorded DRM source hashes matched
the checked-in sources. The presenter/driver callback fixtures passed, as did
106 Python tests (nine platform/root skips on macOS; one platform skip in the
Linux root builder).

After a further clean kernel54 reboot, the saved KMS hashes and capability-based
activation remained unchanged. Touchscreen/OSK/PAM login again reached the
ordinary Mali-rendered GNOME session. A 304-second session soak ran eleven
periodic motion samples, with 92–158 DECON retirements per sample (1,253 total).
The same shell and boot survived every sample, the panel stayed active, and
kernel taint stayed0. No new graphics/kernel fault signatures were found in
that interval. This is a bounded periodic-workload soak, not continuous maximum
GPU load or proof of hours-long reliability. The completed test unit and idle
inhibitor were removed; normal GNOME locking remains available.

### Kernel54 desktop audio continuity

The owner reported inaudible output, then heavily interrupted speech. A normal
PipeWire playback test reproduced increasing internal hardware errors, despite
successful pw-play exits. With the default S16LE stereo 48 kHz geometry
(period1024, buffer32768 frames /128 KiB), the eight-second fixture observed
20 additional sink errors between active samples and23 backwards ALSA pointer
transitions. MAX98506 repeatedly restarted within the same playback stream.

The guarded rules now request period2048, eight periods (buffer16384 frames /
64 KiB) and4096 frames of headroom. The smaller ring alone passed the short
trial but had one error in a20-second trial. With headroom, a subsequent
20-second trial had zero hardware errors and zero backwards pointer samples.
This establishes an effective desktop configuration, not the exact register or
firmware root cause of the larger-ring failure. No amplifier boost, calibration,
firmware or partition was modified. The previous rules/manifest remain privately
backed up; the installed startup manifest was updated and its guard passed.

The owner confirmed that the standard Front Center voice was audible without
interruptions after the ring change. The final five-second duplex trial had
zero sink/source hardware-error growth, advancing RDMA0 and WDMA1 pointers,
both expected synthetic tone responses in microphone data, and zero steady
capture clipping. Volume/mute were restored and no new kernel fault signatures,
boot change or taint change were seen. Raw microphone audio was not saved.
Cold capture still has a transient concentrated in its first100 ms; the test
reports the first250 ms separately and does not certify speech intelligibility
or startup quality. This remains an audio quality issue to resolve.

GNOME multimedia-key actions changed sink volume from0.67 to0.61, muted the
speaker and muted the microphone through the standard services. Original levels
and mute states were restored. PipeWire, pipewire-pulse and WirePlumber were
enabled; built-in speaker/mic default names persisted through policy restarts.

### Kernel54 power state versus unresponsive input

A later apparent freeze was recovered without reboot by reconnecting USB.
Recovered logs showed a normal power-key suspend request followed by actual
suspend-to-idle, lasting about126 seconds until a PMIC/charger wake. An earlier
instance similarly remained asleep about189 seconds. These instances were
actual sleep, not proof of a persistent kernel deadlock. GPIO power-key wakeup
was enabled and its DT wake property present. Auto-suspend on AC/battery was
`nothing`, logind idle action was ignored, and Android autosleep was off.

The power-key service previously requested sleep without first blanking the
panel. It now forces DPMS off while the user session is available, verifies the
hardware runtime state and cancels sleep if the panel stays on. It restores the
display on a failed sleep request. Wake resets the X11 screen-saver timer before
DPMS on; a live counter query measured214214 ms before reset and133 ms after.
This does not unlock the session. The installed file was backed up and checked
against its expected previous hash; no kernel or partition was changed.

A live barrier fixture verified active panel -> hardware off -> simulated sleep
request -> active panel. A subsequent normal systemd suspend trial programmed
a20-second alarm and completed in21.03 seconds including setup. It retained the
same boot and GNOME process, returned with an active panel and the screen lock
still set, and added zero kernel fault signatures. Kernel taint512 predated the
trial and remained unchanged. The recorded wake IRQ was213 (PMIC); that number
alone does not identify an individual PMIC source. This is a bounded timed-wake
result, not repeated physical-button/OSK acceptance or a declaration that all
kernel errors are eliminated.

### Kernel54 lock keyboard and normal session recovery

The lock investigation captured `Argument descendant may not be null` in
`keyboard.js` through the unlock dialog, and a disposed-input-device stack in
automatic keyboard detection after X11 input refresh. The final overlay adds
only a missing-actor guard and skips automatic device inspection when the
accessibility keyboard is explicitly enabled. Native keyboard forwarding,
the distro unlock dialog, screen locking and PAM are retained. No global
event-forwarding replacement or credential handling is shipped.

An experimental forced restart of the Shell service activated GNOME's
failed-session target. The owner's white "Oh no!" screen was this failure UI;
a running replacement Shell alone was insufficient to recover the session.
Recovery used normal session shutdown and fresh touchscreen GDM/PAM login.
The final installer never restarts Shell. Its root-owned files, GPU manifest,
startup hashes and original-resource pins passed readback verification; the
experimental unlock-dialog resource was removed. It rejects changed original
GNOME resources until reviewed again after an update.

Early blind-coordinate trials entered input before the keyboard was prepared,
and sometimes used GDM entry coordinates for the different unlock layout. They
do not establish a routing defect or validate the discarded broad forwarding
prototype. The corrected private device harness waits for the actual protected
entry's focus and visible numeric keyboard using accessibility metadata. It
replays touchscreen events and verifies exactly one additional character per
key, without reading protected text. The owner-provided secret and test payload
remain outside Git. X11 root screenshots did not capture the actual composited
lock surface and were not used as evidence of authentication state.

With the final two-guard overlay loaded in a fresh normal session, touchscreen
GDM/PAM login reached GNOME. A subsequent20.41-second suspend/resume, including
setup and using a20-second RTC alarm, retained the same boot and Shell, restored
the panel and kept the screen locked. The prepared OSK then accepted all touches
without duplicate/lost characters, retained its numeric page and completed
normal PAM unlock. The failed-session screen was absent. Kernel taint remained
the pre-existing512; both the timed sleep and unlock intervals added zero kernel
fault signatures. GNOME still mapped Mali, reported Mali-G71, owned the KMS card
and retired60 frames without CPU pixel transfer. This bounded trial does not
certify indefinite reliability, eliminate the previous DWC3 warning, or replace
physical power-button wake acceptance. The generated-method fixture and JS/Python
syntax checks also passed.

### Kernel55 USB sleep ownership and transport recovery

A kernel54 host USB re-enumeration during timed sleep removed the Mac's USB
interfaces while the phone continued reporting `CONFIGURED`. Wi-Fi stayed
usable. A composite-only disable/enable attempt failed to restore the host
interfaces and added three DWC3 failure messages, including an ep0out enable
failure. Cycling the full peripheral/PHY path restored the actual host serial
port and model/kernel-verified USB SSH without reboot or owner cable action.
That first recovery still logged two errors while stopping the already broken
controller. A subsequent healthy reset with the versioned recovery tool added
zero USB failures and zero kernel fault signatures. These are separate outcomes;
device-side `CONFIGURED` is never treated as host transport acceptance.

The retained warning trace enters EndTransfer from resume -> OTG ready -> gadget
stop -> composite disconnect. Proposal0053 addresses the suspected hardware /
software sleep-state mismatch by quiescing the peripheral while clocks and PHY
are available. It keeps physical ID/VBUS inputs so the normal resume state
machine initializes a fresh peripheral, and excludes host-role policy changes.
A runner which passed its early ready check must check again under the mutex.
Real halt errors propagate, retain runtime/PHY ownership and reject system
sleep while attempting to restore the peripheral. Endpoint warnings are kept.

The fresh pinned-source kernel55 build and genuine builtin-LZ4 checks passed.
Its kernel configuration and external ramdisk match54. Semantic DT comparison
found exactly one added boolean on the Korean board's DWC3 node, with all other
properties and reservation ranges unchanged. Fresh recovery backups, matching
stock recovery material, BOOT capacity/hash/readback and protected-partition
hashes were checked. Only BOOT was written; USERDATA was not rewritten.

Kernel55 booted, passed normal touchscreen/OSK/PAM login and selected Mali/KMS.
The saved boot-start ring covered uptime0, had taint0, zero fault signatures and
zero DWC3 failure signatures. The USB quiesce/restart markers were actually
observed in 20.30-, 45.15- and 180.41-second timed cycles, with `CONFIGURED`, no
boot change, no taint change, no new USB failures and no new kernel faults.
Actual USB SSH and, after the long cycle, USB serial were independently verified.
The second and third cycles exposed a separate GNOME presenter timeout and are
**not whole-desktop suspend passes**. Display-session qualification is recorded
separately; USB success does not excuse those failures. A changed Wi-Fi DHCP
address was read over the verified transport and checked with the same pinned
SSH key before updating the private fallback record.

The explicit recovery tool was installed root-owned and hash-checked, without
automatic activation. Three fault-injection fixtures checked wrong-role/function
refusal, cleanup after a failed wait, and not overriding a real unplug/host swap.
The actual kernel helper fixture passed quiesce, unchanged ID/VBUS, failed-halt
restore, host exclusion and the stop/runner race under ASan/UBSan. These bounded
tests do not establish indefinite reliability or physical power-button wake.

### Kernel55 GNOME presentation deadlines

The 45.15-second USB trial ended GNOME with presenter errno110, submitted=1 and
exit35; normal session recovery was required. An initial fresh post-unblank
budget passed a44.86-second trial but failed the180.41-second trial. Those
failures are retained and are not USB-driver or kernel-reboot failures.

The final presenter additionally compares elapsed BOOTTIME and MONOTONIC. A
normal sleep interval is excluded from MONOTONIC, so merely checking whether a
poll overshot that deadline can miss resume altogether. The late-clock fallback
is retained for other scheduling/kernel behavior. The real production-method
ASan/UBSan fixture adds a180-second BOOTTIME-only gap and a wake at the last
off-panel deadline. The old method fails the new fixture. The final method
passes while preserving actual-event retirement, bounded powered timeouts,
DMA-BUF identity, cache bounds and ambiguous-buffer retention.

The rebuilt AArch64 bridge and probe were installed through atomic root-owned
file replacement with prior-file backups, full GPU manifest/startup hash checks
and readback. Normal logout/login activated the bridge; no forced Shell reload
or authentication change was used. The next179.30-second timed cycle retained
the same boot and GNOME process, panel power and the lock, with taint0 and zero
new USB/kernel faults. Actual KMS frame-retirement logs and touchscreen/PAM
unlock were observed afterward. That cycle did not emit the new wait-extension
marker: this is bounded runtime acceptance, not proof of the exact cause of
both earlier exits or an overnight stability guarantee.

Lock qualification now also reads logind's actual `LockedHint` and verifies its
clearing through normal PAM. ScreenSaver.GetActive alone is insufficient: a
later live sample returned false while logind correctly reported locked and
GNOME owned the modal input grabs. The interim test interpretation of missing
automatic locking was incorrect. No unlock/authentication bypass was added.

### Kernel55 SensorProxy release after inactivation

GNOME logged `Release of light sensors failed` with claim authorization denied
while its session became inactive. Ubuntu SensorProxy3.5 checked the claim action
for both Claim and Release. Patch0001 retains authorization for new claims and
leaves `client_release()` restricted to the unique caller's existing table
entry. It does not grant another client's reference or bypass authentication.

Actual unmodified dispatch/refcount/release methods failed the inactive-own-
release fixture. The patched production methods passed with real GLib under
ASan/UBSan: new unauthorized claims fail, own inactive release succeeds, a
foreign release does not remove ownership, and polling stops only after the
last reference is released. Unknown methods remain rejected before dispatch.
The pinned Ubuntu source plus the unchanged SSP backend cross-built for
AArch64. The installed prior daemon matched a retained reviewed build; the
replacement was installed root-owned with verified backup and rollback, then
the normal service was restarted. Existing calibration/mount-matrix and
startup/lease recovery helpers were kept.

Both native accelerometer and ambient-light interfaces returned. Later samples
reported genuine158lux; `undefined` orientation while flat is not a fabricated
pose result. An actual inactive unprivileged client could not make a new light
claim, while an unowned release returned a harmless no-op. The subsequent
29.91-second direct-systemd test had no new light-release denial, no GNOME frame
failure and no USB/kernel fault. Physical heading, steps, motion/brightness
response on55 and long-term power consumption remain separate acceptance work.

### Kernel55 power-key lock readiness and desktop integration

The root power handler now uses logind's Suspend method and its normal desktop
notifications. It honors `ubuntu-lock-on-suspend` and the lockdown setting,
requests the active session's standard lock and verifies logind `LockedHint`
before the existing hardware-blanking barrier. It never sets that hint itself
or submits credentials. If locking cannot complete, sleep is canceled and the
display is restored. A locked session with ScreenSaver.GetActive=false is
accepted as locked, without waiting indefinitely for the shield animation.
The interim GetActive-based lock-check attempt timed out safely and did not
enter sleep; it was replaced, rather than changing authentication policy.

The final handler was installed with a pinned previous file, verified private
backup/readback and an active service. Seven tests cover idle-reset ordering,
lock-before-blank-before-logind ordering, rejected lock/sleep/blanking, honoring
the lock setting and the already-locked-but-inactive-shield case. A live trial
started with actual LockedHint=false, used this handler, slept30.15seconds and
returned with the same boot/Shell, active panel, actual LockedHint=true,
configured USB and zero new USB/kernel faults. Light-release denials and GNOME
frame failures were also zero. The readiness-based touchscreen/OSK harness then
completed normal PAM and checked actual LockedHint=false, no duplicate/lost
characters and no failed-session UI. Synthetic XTest motion is not physical
touch acceptance, and physical button wake remains a separate check.

After the kernel55 resume work, a bounded desktop duplex audio trial again
passed: zero sink/source hardware-error growth,186 playback and224 capture
pointer positions, both expected synthetic tones detected in the mic, no
steady clipping or new kernel faults and restored volume/mute. The first
250ms still contained203 clipped samples. Cold-capture startup quality remains
open; no raw microphone audio was saved or new physical listening confirmation
claimed. SensorProxy and the ordinary audio services remain enabled.

### Kernel55 native CP RAM boot

Read-only inspection found SS355AP using the SS310AP/SIPC5 SHMEM driver, OFFLINE,
with no active users of the three bootstrap/control nodes. The own RADIO's
BOOT/MAIN/VSS section CRCs matched. Existing NV has the expected1MiB length;
its bytes matched the privately extracted verified EFS backup. A plain MD5 did
not match its companion file; no claim of corruption was made from that
comparison, no regeneration was attempted and the existing bytes were retained.

The new bounded native tool validates the exact layout, reserved-memory bounds,
non-overlap, CRCs and private hashes before any modem IOCTL. It uses packed28-
byte firmware and16-byte security arguments. The pinned old kernel does not
map modern mode7/12 security parameters, so its normal signed BOOT/MAIN path is
used. Only reinit return11 is accepted; normal verification must return0.
Eight tests cover invalid data, real pointer/layout, nonzero return propagation,
ordering/failure and truncated replies. Public Samsung/Lineage source blobs
were verified against their pinned Git tree and attribution/license retained.

All seven most recent pre55 partition backup files and the matching stock
recovery were verified on the host. The older backup's EFS hash differed; the
most recent pre55 EFS matched the running device. PARAM differed from the
preboot backup in three bytes (offsets0x700200,0x700cfa,0x700cfb) before any CP
trial. Original backups were kept and the current PARAM was separately captured
and pinned; no field meaning or cause is inferred. Preflight then matched all
five protected current hashes and the original NV. It does not silently accept
arbitrary future differences.

An independently supervised65-second systemd trial actually loaded the four
sections into CP RAM, passed signed verification0, received both boot replies,
observed CP_START/INIT_END and normal init completion, and reported ONLINE
both immediately and five seconds later. Cleanup reset/powered off the CP and
read-only state returned OFFLINE; unit exit0. No raw partition/NV storage write,
Android init, crash/dump/panic/reboot command or status-clearing IOCTL was used.
Post-trial preflight again matched every protected/NV hash. The boot was the
same with taint0; the ordinary GPU manifest/startup hashes stayed valid and
failed-session UI was absent. The subsequent normal PipeWire duplex had zero
hardware-error growth,182/221 playback/capture positions, both test tones and
zero new kernel faults. Its193 startup-clipped samples remain a known issue.

This is CP bootstrap acceptance, not cellular service. ModemManager still lacks
a compatible native SIPC/RFS/control backend, and the trial is not enabled at
boot. No SIM was available. Registration, data, calls/SMS/VoLTE, persistent
modem crash recovery and modem sleep/reconnect remain open.


### Experimental SIPC status and recovery boundary

A second independently supervised CP trial added an original bounded FMT/RFS
receiver and two read-only GETs, power state and SIM status. It does not enable
RF, submit a SIM PIN, answer RFS or write NV. Five tests pass fragmented and
coalesced parsing, invalid lengths, exact query restrictions, sequence/type
correlation and truncated status rejection. Its wire-format reference is the
pinned public Lineage libsamsung-ipc source; that older device table does not
supply a G955N/SS355 backend. It was not installed as one.

USB SSH, pinned Wi-Fi SSH and the dedicated serial console stopped responding
after this trial was started. The unit's actual failing stage and cause have
not been recovered; neither query success, an automatic reboot nor an idle-
suspend explanation is inferred. The owner was asked only for USB reconnection.
The earlier ONLINE/offline, protected-hash and post-trial GNOME/audio receipt
belongs to the FIRST trial and does not qualify this later experiment.

Offline changes now hold a genuine acknowledged logind sleep/idle inhibitor
through trial cleanup, in addition to the kernel Android wake lock. Real-child
host tests cover ready/EOF lifetime and failure before entering the trial body.
The installed trial predates this correction and the correction has not passed
live acceptance. The existing NV's salted companion MD5 separately matched the
public Samsung format; preflight now checks it alongside SHA256. The total is
11 boot/integrity/inhibitor tests plus5 framing/correlation tests. No persistent
modem service or new kernel was enabled; current failed-trial evidence remains
pending transport recovery.


### Recovered55 freeze and no-query comparisons

USB reconnection and a short power press did not restore any response. The
owner forced a restart. Kernel55 returned with CP OFFLINE and taint0, and native
GPU manifest/startup hashes remained valid. Current protected firmware,
calibration, recovery and original NV hashes matched the privately verified
inputs; current PARAM was archived separately again. The retained previous
journal ended just after the second CP unit started, without a recorded
validation completion or new modem IOCTL sequence. No status-GET cause is
established. Last_kmsg contained bootloader records without a usable Linux
banner and was not decoded as a matched kernel panic.

Read-only partition/NV/CRC checks passed separately without opening a modem
node. The desktop's AC and battery automatic-sleep actions both read nothing.
This does not support an automatic desktop-sleep explanation. The original
buffered block-reader emitted five illegal UFS IOCTL21505 messages, i.e. TCGETS
terminal probing. The explicit os.open/os.read replacement passed three real
full preflights with zero new TCGETS errors, no modem commands and taint0. This
fix is not evidence that the harmless unsupported probe caused the hard hang.
The sleep inhibitor was also moved ahead of hashing/validation; an ordering
regression test rejects the former gap.

With model, stock recovery and seven private backups reverified, a separate
bounded no-query CP trial reached ONLINE, offlined normally, passed six more
full preflights and about60seconds of subsequent OFFLINE observation; unit
completed with taint0 and the connection intact. This is bounded acceptance of
that comparison, not indefinite modem stability.

A subsequent --observe-only trial sent no status request and received genuine
FMT frames after normal CP boot. It then lost USB/Wi-Fi/console response too.
No further modem boot trial is enabled at this checkpoint. Its exact final
stage awaits recovery of the private USERDATA progress stream, which was
fsynced independently of SSH. The host follower stopped early because its glob
also read an older completed run; its partial capture is retained, and the
monitor now requires inactive current-unit state as well as completion text.
Do not use that older marker or a missing transient unit's default Result=success
as a pass: retain LoadState and exact .service journal names. The new collector
also includes the newest individual durable logs.

Sixteen boot/integrity/inhibitor/read/cleanup and six framing/passive tests pass.
They cover actual pipe receive without any os.write, whole-preflight inhibition,
short/EINTR reads, descriptor cleanup, and attempted power-off after reset/log
failure. Added cleanup-stage markers and the later diagnostic changes have not
been exercised on the now-unreachable phone. No new kernel was flashed, no
permanent CP service was installed and the normal GNOME authentication policy
was not changed. The current scripted GDM/PAM attempt did not complete; it is not
an owner-confirmed physical-login regression, and no autologin was substituted.


### Ordinary USB existing-log audit (2026-11-21 KST)

Read-only macOS USB records from08:14–09:12 and existing Ubuntu55 receipts
were compared without handset/SSH access or a new test. Selected19/44/179-second
host reconnect gaps align with the retained controlled sleep cycles. Chrome/
ChatGPT exclusive-open denials establish application contention, not a proved
CDC/serial disconnection cause. Cable/port failure and recent ordinary-use USB
failure cannot be isolated from these logs alone. No setting, USB state, kernel,
application ownership or log was changed/cleared. The excluded modem work was
not retried or modified. See usb-existing-log-audit.md; this is a diagnosis
boundary, not a newly verified USB fix or live connectivity pass.


### Existing-log narrowing of the later USB nonresponse

The10:25–10:55 KST macOS collection records three endpoint0 timeout
completions,39 transaction errors and two bulk-pipe aborts against the S8+,
without a named S8+ detach event in the later interval. This is request
nonresponse, not proof of a healthy cable or a whole-system hang. The final
kernel follower stopped early, so its last line is not a proved freeze site
and absence of a suspend/panic marker in that short capture cannot exclude
a later transition. Host machTimestamp ordering was checked within one boot;
a wall-clock-adjustment warning limits precise cross-clock correlation.
No handset/SSH access, excluded test/code work or settings/firmware change was
performed. See usb-response-loss-window.md for remaining candidates and limits.


### System Monitor ordinary desktop launch (2026-11-22)

The live SM-G955N/kernel55 owner session had System Monitor46.0-1build1 and a
valid org.gnome.SystemMonitor.desktop entry. Initial direct and desktop-entry
launches registered the application but exposed only an unmapped1x1 X window
during the observation. Both GL and Cairo trials showed this condition while
logind reported LockedHint=yes. That does not establish the cause of the
owner's earlier app-grid failure. The owner later confirmed a visible, updating
window during the Cairo comparison after unlocking.

A GNOME stack snapshot in g955n_kms_present/wait_readable was initially
interpreted as a stall. A later stack was in the ordinary GLib main loop and
ScreenSaver.GetActive replied in0.03seconds. The snapshot is therefore not
proof of a deadlocked presenter or a justification for a driver replacement.
An incompletely supplied diagnostic launch context also produced a linker-path
error; the actual Shell and user activation-manager GPU environments matched.
That diagnostic error is not attributed to the normal app-grid launcher.

After the owner unlocked, the original GL configuration produced a sized
window in1.04seconds. The comparison unit was then stopped and the original
desktop entry launched through Gio.DesktopAppInfo using the actual Shell
environment, with child output detached from the SSH capture pipe. Its launcher
returned success and a normal window became IsViewable in1.11seconds
after the launcher returned. The app retained GSK_RENDERER=gl, mapped the Mali
vendor library and had no swrast mapping. These are process/window and library
observations, not an independent GPU benchmark or physical touch retest of
this final launch. The owner's visible-update confirmation belongs to the
preceding Cairo trial, not the final GL run.

The graph-update-interval readback remained100ms. No per-user desktop override,
software-renderer default, authentication change, kernel/firmware update or
modem/USB recovery was installed. The temporary idle inhibitor was released
and the comparison unit was inactive. The app was left running from its normal
desktop entry. Recovery is observed; recurrence prevention and the original
failure's cause are not qualified. Private evidence is under
artifacts/system-monitor-current/normal-final.private.log.


### GNOME app-grid touch cancellation repair (2026-11-22)

The owner reported that Settings and other apps also failed from the app grid.
The installed entries and activation-manager GPU environment were valid. Files,
Help, xgps and Software & Updates could create viewable windows when launched
directly, so that observation alone did not qualify grid activation. A bounded
app-icon-only extension recorded the failing grid path: BUTTON_PRESS reached
software-properties-gtk.desktop, pressed became true then false, but no native
clicked signal or application launch followed. The touchscreen had no held
tracking slots or BTN_TOUCH between tests.

The stock46 app-title hover/focus reallocation and AppIcon's unconditional leave
fake_release interacted with X11 DND grab crossings. Holding title allocation
alone improved but did not eliminate the failed clicks. The final patch keeps
a real primary press through a synthetic leave only for the same device, at
most600ms, inside both original/current mapped reactive bounds, without drag or
open menu. Actual leave, touch cancellation, drag, menu and release clear the
record. It never synthesizes clicked or invokes application activation itself.
Pointer-hover title expansion is disabled on this handset; keyboard focus and
explicit menu highlighting can expand outside a held press.

Initial repetitions mixed XTEST mouse parking with touch replay and were
excluded from hardware acceptance after that difference was identified. The
controlled comparison parked through the actual sec_touchscreen evdev device,
opened the grid, and replayed the same fresh touch. With the original resource
restored, one of three trials activated and two lost the click. The final
resource passed an initial3/3 and, after the original-code comparison and final
installation,6/6 with120/300/450ms presses. Each accepted click closed the
overview normally; the final Software & Updates window was separately verified
IsViewable. These are real-device event-replay results, not optical latency or
a long-term reliability guarantee. The owner also reported the app opening
during the investigation; that is not substituted for every replay result.

Additional touch trials activated Software & Updates, Language Support,
Additional Drivers and Settings. Language Support and Software & Updates also
created normal X11 windows with the diagnostic extension disabled. Long hold,
drag outside and an outside/back cancellation did not launch the app; a normal
tap afterward did. Actual generated-method fixtures check native release,
same-device/bounds/time/visibility/drag/menu cancellation, duplicate release,
label allocation and keyboard-focus highlighting. Full generated-module syntax
was checked. An AT-SPI-focus plus XTEST Return/Space activation probe did not
activate the app, even though accessible focus was reported; it is not counted
as a keyboard pass. A physical keyboard was not tested and that route remains
unqualified; the native key press/release implementation was not modified.

The root-owned overlay, manifest and default record were installed atomically
with matching prior backups. Source and payload hashes, existing GPU hashes,
readback and ownership passed. The startup stock-resource pin covers
appDisplay.js, so a GNOME update requires review. Normal GDM/PAM login loaded
the resource; no kernel, firmware or graphics library was replaced. The final
GNOME mapped Mali without swrast, held the KMS card, reported kernel55/taint0,
and retained the100ms System Monitor preference. Both saved user extension
preferences were restored, diagnostics were inactive and the mode-required
direct-panel extension remained enabled. A final touch launch after this
cleanup passed, confirming the repair does not depend on the diagnostic module.

Private receipts remain under artifacts/system-monitor-current/, notably
native-park-stock.private.log, native-park-final-six.private.log,
native-multiple-apps-final.private.log, gesture-regressions.private.log,
no-diagnostic-acceptance.private.log, final-runtime-receipt.private.log,
restore-session-preferences.private.log and final-integrity.private.log.
The first historical System Monitor failure had no equivalent captured click
trace; these results qualify the reproduced grid-cancellation defect rather
than retroactively proving every earlier startup failure had the same cause.


### X11 touch replay with stock GNOME Shell and GDM (2026-11-22)

The live SM-G955N was running Xorg 21.1.12-1ubuntu1.9, libinput
1.25.0-1ubuntu3.7 and Mutter 46.2-1ubuntu0.24.04.18. The touchscreen reported
direct XI2 touch. The baseline loaded the original Ubuntu appDisplay resource
and a passive trace extension. In four replay trials Software & Updates failed
to activate. The independent evdev and libinput readers recorded both ends of
the test contacts. The Shell saw emulated button presses from X11 at the proper
icon coordinates. Logged failures cleared the pressed state before the contact
ended, with no drag, menu or clicked signal. A bounded debugger capture
identified the AppIcon call from clutter_stage_update_device under
meta_cursor_tracker_set_pointer_visible. This places the defect at Mutter's
Clutter repick, after the original input reached the compositor.

The package already carried the upstream absolute-coordinate repick for
incoming emulated touch. The cursor visibility change initiates a new pick
without an input event and loses that decision during the press. This patch
remembers the emulated button state for automatic repicks while its implicit
grab is active, clearing it at cleanup. It keeps real bounds checks and event
delivery. A fixture extracted the original and patched decision from the
source and checked the lost focus case, ordinary pointer, native touch and
post-release behavior.

The patched shared library cross-built from the hash-checked Ubuntu source
archives with the package patches applied. The candidate's initial build-tree
RPATH was normalized before graphical activation. The final AArch64 ELF agreed
with the matching Ubuntu binary for SONAME, installed RPATH, NEEDED entries
and all 1,202 public exports. Its installed SHA256 was
9ec9d72080a958fda83b22bc57911cd7205ed32e0aefe5aef8be964fdb13e83d. The stock
library and previous GDM and GNOME resources were backed up. The local
appDisplay, keyboard and GDM resource overrides were removed and the existing
GPU startup hashes were verified. The passive diagnostic extension was disabled
and the prior extension preferences restored.

Using the actual SM-G955N evdev and X11 routes, the stock Ubuntu Shell app grid
activated Software & Updates in 6/6 repetitions with 120, 300 and 450 ms
presses. Three included a mouse-to-touch transition. Software & Updates,
Language Support, Additional Drivers and Settings also activated in a separate
group. The Software & Updates and Settings windows were confirmed viewable.
Long hold, drag outside and leaving/re-entering a cancelled tap did not launch
the app, and the next normal tap activated it. The same kernel55 and Mali/KMS
output remained active and the kernel taint readback was 0. System Monitor
retained its 100 ms refresh preference.

Both normal GDM sessions loaded the replacement Clutter library, X11 and
unmodified GDM resources. Real-device touchscreen event replay selected the
account, brought up the password prompt and entered the password through the
on-screen keyboard, completing ordinary PAM and starting the desktop twice.
The counted repetition opened the password prompt on the first account tap.
Verification used replay through sec_touchscreen on the physical handset.
A separate manual finger acceptance run and suspend/resume qualification were
not performed for this change.

The private receipts are under artifacts/x11-touch/ and include the stock
combined input trace, full cancellation stack, final-apps, stock-shell-window
and stock-gestures records.

## 2026-11-22 — Native GNOME hardware integration on kernel55

- The standard SensorProxy proximity interface advertises availability. A
  live D-Bus claim started the proximity FIFO and reported four near/far pairs
  while the owner covered and uncovered the handset sensor. The client released
  the claim and confirmed the original scan, length, enable and polling
  attributes. No synthetic sensor events were used.
- SensorProxy exposes the accelerometer orientation and measured ambient light.
  GNOME's automatic-brightness setting was enabled. The normal X11 session's
  fixed `default` output exposes no runtime rotation, and Mutter reports
  `PanelOrientationManaged=false`. GNOME's rotation lock still requires an
  actual rotatable built-in output with correctly mapped touch coordinates.
- GeoClue is installed and Ubuntu gpsd has no configured input. The vendor
  location hub already owns `/dev/ttyBCM` and the Broadcom sensor/control
  devices. The examined live vendor configuration provides no exposed NMEA
  endpoint. GNSS location acceptance requires a vendor location producer and
  a fresh fix delivered to GeoClue.
- ModemManager is running and lists no modems. The exposed Samsung SIPC
  channels do not supply a supported control interface to ModemManager. Mobile
  Network settings and SIM registration are pending a functional backend.

### Automatic brightness ramp on kernel55

The Ubuntu 46.0-1ubuntu1.24.04.1 ARM64 power candidate built with the Ubuntu
source patches, and the device resolved its dependencies without undefined
symbols. A local fixture executed the patched ramp step and covered gradual
convergence, a missing write acknowledgement and a disabled adjustment.
Offline staging accepted the matching AArch64 build and rejected a rootfs with
a different package version.

The first activation attempt exposed a stalled graphical session. Mutter's
DisplayConfig and IdleMonitor calls timed out, including against the original
power service, and the compositor backtrace showed a synchronous KMS page
completion wait. X11 reported the monitor off. The established X11 wake
operation restored both Mutter calls without restarting the desktop or
touching login state. Retrying the version-matched power service then passed.

The running candidate reported 6% via its GNOME D-Bus brightness property.
The standard automatic-brightness setting accepted off and on, and the
original on value was restored. Accelerometer, ALS and proximity remained
available. A 32-second live recording saw a stable 338 lux at 6% brightness.
The ramp code is fixture-tested and installed; a timed physical light change
and optical transition are still open. This recording also does not qualify
the display path across arbitrary DPMS and system sleep sequences.

### DECON off-panel flip deferral on kernel55

A prior locked session tied up Mutter's main thread in the synchronous DRM
completion wait after X11 reported DPMS off. The new userspace presenter
yields while the connector is blank, retaining the current and pending
scanout buffers. Its X11 integration can use a third buffer to continue
handling redraws, and releases retained buffers only when the corresponding
replacement has reached the panel.

The host KMS fixture passed blank-before-submit, blank-after-acceptance, real
wake completion, timeout and DMA-BUF identity tests. A fixture running the
actual X11 ownership code passed 150 swaps while blank, followed by wake
with retirement of both replaced buffers. The AArch64 compositor module
built from the pinned sources. The owner's ordinary GNOME X11 session loaded
it via the built-in shell restart, with the same process and open session.

On the physical handset, three X11 DPMS off/on cycles passed. During each off
interval, both Mutter DisplayConfig and IdleMonitor calls completed. Each
wake retained the same GNOME process, Mali library and DECON DRM file. The
installed startup manifest and module digests matched after the test. A
separate system suspend and long unattended wake soak remain unqualified
for this module revision.

### Kernel55 suspend follow-up after the DECON userspace fix

A 25-second RTC alarm was programmed for the normal system suspend route.
The kernel journal recorded suspend entry and exit 25.79 seconds apart.
USB transport dropped during the test and returned. Once connected, the
owner's original GNOME process still mapped the candidate and held DECON,
Mutter answered the idle query, Wi-Fi was connected, the USB gadget was
configured, and the RTC alarm was clear. The transport timeout prevented a
continuous remote trace across the sleep interval.

### Native GNSS HAL and sensor follow-up

The handset's vendor GNSS engine started from a standalone scratch
configuration with the original XML namespace. Initially its FIFO opens and
the HAL's FIFO opens targeted different directories. Sharing the stock
`/data/vendor/gps` path within the trial allowed mode selection and start.
A longer session previously crashed in the location request marshaller.
The matching vendor library calls the AArch64 callback at offset 96 with one
boolean. The corrected client handled one request over 75 seconds without
that crash. HAL open, initialization, standalone mode and start returned
success; stop returned -1. The test produced no NMEA, satellite reports or
fix callbacks. GeoClue availability remains dependent on real receiver data.

A four-second native IIO capture recorded 19 rotation vectors, 19 gyroscope
records, 16 calibrated-magnetometer records and one step-counter record
with total zero while stationary. The original buffer and mask state was
restored and SensorProxy restarted. The first rotation vector's magnitude
was approximately 1,000,000 raw units, so a Q30 conversion is inappropriate
for this device. Physical heading calibration, a step increase and GNOME
rotation remain unqualified.

### Kernel55 location integration and sensor recheck

Ubuntu Location Services is enabled. Daemon and socket files passed readback
and systemd verification. The ordinary GeoClue demo received coarse network
locations with 25–26 km reported accuracy. The GNSS service accepted an
actual GeoClue connection. The vendor HAL accepted NTP-synchronized UTC,
cached network position and 122,527 bytes of fresh Broadcom orbit data from
the phone's own configured source. The assistance cache was reused on
subsequent requests. Network coverage submissions are disabled.

Process and filesystem checks showed the sensor hub and vendor GNSS engine
initially opened different instances of their named FIFO. After sharing the
existing vendor IPC directory, both processes opened the same pipe pair and
the HAL produced valid NMEA. An independent local reader received GGA, GSA
and RMC messages with zero fixed records.

The remaining early receiver exit was an actual SIGSEGV in
NdkSensorsInfo → NdkSensorsStart, where the optional Android inertial fusion
expects Android SensorService. The private vendor configuration now disables
that option. A supervised retest produced 245 checksum-valid NMEA sentences
with successful start and stop. The standard Ubuntu sensor service stays active.

Owner motion produced transitions between `normal` and `left-up` in
SensorProxy and real ambient-light changes. The stock orientation-lock policy
accepted on and off and was restored to its original value. XRandR reported
the fixed `default` output and rejected a left-rotation dry run. Mutter's
`PanelOrientationManaged` remains false. No genuine ModemManager modem was
present, although the Samsung SIPC device nodes were available for a future
qualified backend. LTE cell-based lookup and operator registration were not
exercised.

In the 180-second trial through the installed GeoClue service, the corrected
receiver stream delivered 1,389 checksum-valid NMEA sentences and stopped
with a zero HAL result. No satellite-status report or location fix was
received. The desktop client continued to get the network estimate with
25 km reported accuracy. Readback matched all ten deployed runtime files.
The Location Services preference was enabled, system time was synchronized,
and the sensor hub, SensorProxy and GNSS socket were active.


### Field GNSS and recovered LTE trace on kernel55

After moving the handset to a location with better sky visibility, the pinned
Wi-Fi host key identified its new lease. The normal GeoClue client started
with the 25 km network estimate. A 275-second request delivered 3,526
checksum-valid NMEA records, 144 HAL location callbacks and 246 nonempty
satellite reports. GeoClue then reported estimates down to 1 m. This is the
accuracy reported by the service. Absolute position error was not measured.
The HAL stopped with result zero. No coordinates or AP identifiers are retained
in the shared record.

The new GNSS BSP preparation unit ran successfully on demand on the handset.
The startup now allows the original hub to create its FIFO before opening the
vendor engine. A 95-second integration check then produced 606 NMEA records and
a successful stop, with only network estimates during that shorter interval.
A second 275-second acquisition ended normally with 2,244 valid NMEA
records, no satellite reports and only network estimates. The Broadcom
hub recorded CORE_ON and CORE_OFF for each trial, with no system suspend
between those markers. Repeatable satellite acquisition remains open.
The offline GNSS staging path was exercised twice in the Ubuntu builder with
the real reviewed ARM64 client, a fixture Ubuntu group database, and the socket
enablement link. It rejected a non-ARM64 input without replacing the client.
No newly generated rootfs was installed for this check.

The recovered, fsynced log for the earlier passive CP trial reports 28 FMT
frames, two RFS frames, zero transmitted status queries and no RFS replies.
Its last durable entry is CP ONLINE after the observation completed. No
shutdown completion or post-off read appears. The retained kernel journal
ends earlier, so the failure is narrowed to after passive observation and
before confirmed CP cleanup. It cannot distinguish reset, power-off, cleanup
of the endpoints or a concurrent kernel failure. Source inspection also
shows that the CP reset IOCTL can panic when the PMU reset does not reach
its expected state. The recovered record does not show that timeout.
ModemManager still exposes no usable modem, and SIM registration and mobile
data remain unverified.


The bounded CP trial now records start and completion for reset, power-off,
each endpoint close and wake-lock release. If an endpoint close raises,
the remaining closes and wake-lock release are still attempted. The host
regression test injects an RFS close failure and verifies the remaining
cleanup order and incomplete marker. This is a diagnostic improvement.
The modified trial has not been run on the handset.


### Standard Compass delivery on kernel55

The SM-G955N rotation-vector sensor advertises the pinned 25-byte packed
layout. The new ARM64 SensorProxy backend published 37 finite heading updates
to the standard Compass API during one five-second claim by the Geoclue
account. Release cleared the rotation-vector enable bit and restored scan,
buffer length, enable and polling. The same service still advertised
accelerometer, ambient light and proximity. Cardinal, tilted, wraparound,
zero and vertical-vector math fixtures passed. Absolute heading, movement
tracking and physical calibration are open. No latitude or longitude was
requested or recorded during this check.


### Mali native-buffer rotation on kernel55

An AArch64 EGL diagnostic used the same pinned libhybris EGL libraries and
owner X11 display as the normal session. Mali-G71 rendered both 90-degree
turns from a 2960x1440 RGBX gralloc buffer into a 1440x2960 RGBX gralloc buffer.
Both native handles matched the direct presenter's linear layout and each
turn's four pixel regions matched their expected colors. Diagnostic FBO
readback verified the result; no CPU mapping was used in the transform.
The test did not control the panel, acquire DRM master or replace GNOME.


### Repeated modem shutdown on kernel57

The timer cancellation patch applied to the pinned kernel and passed the
actual-helper fixture. The kernel57 build plan adds only proposal0055 to
kernel55. Kernel config, board DT and initramfs are byte-identical. A fresh
TWRP capture verified all seven partition backups and the current kernel55
rollback image. Only BOOT was written, and readback and protected partitions
verified before reboot. Kernel57 booted with taint0 and the standard GDM,
SensorProxy and GNSS socket active.

The first modem preflight refused a changed PARAM hash before powering the
CP. The current PARAM was archived independently and checked twice. Its
three differences match the previous recovery-to-normal boot history pattern.
The original raw backup is preserved. No firmware or NV writes were made.

On the same kernel57 boot, four passive and three read-only GET trials sent
the reviewed RAM image, received live SIPC frames and completed reset,
power-off, endpoint close and wake-lock release. All seven ended OFFLINE with
taint0. The control experiment changes the kernel timer code and uses enhanced
userspace cleanup tracing, so it does not establish the exact historical
hang site. The live dispatcher separately tracked the two correlated generic
GET results and asynchronous status notifications. The firmware's SIM
initialization/ready notifications do not verify a physical SIM or carrier
registration. No typed GET state reply was accepted. The RFS endpoint received
two command 0x11 frames in the passive capture, and no RFS reply was sent.
ModemManager still lists no modem.


An additional RTC-alarmed freeze test recorded a 25.49-second interval
between the kernel suspend entry and exit messages. Both USB and Wi-Fi
answered afterward with the pinned handset key and the same boot ID. GDM,
SensorProxy and the GNSS socket were active, taint remained zero and the
RTC alarm was clear. The first duration checker used the BOOTTIME/monotonic
difference, which did not advance during this s2idle interval. Acceptance
uses the kernel PM records and the independently checked transport recovery.

### Kernel57 SM-G955N runtime rotation

A separately started Xorg exposed a connected 1440×2960, 60 Hz `DSI-1`
with `ConnectorType: Panel`. Manual RandR transitions normal, left, right,
inverted and normal checked all four physical framebuffer regions after
each transition. An independent Mali-G71 probe verified the exact
production GPU transform by readback and checked the producer EGL binding.
KMS accepted the generated DMA-BUFs in one modeset and three completed flips.
The probe's CPU readback was used only for pixel verification. The standard
connector and buffer lifetime paths handled the panel submissions.

A temporary GNOME trial stages the two drivers, Xorg configuration and GPU
manifest together. Test status and limits are in
[native rotation requirements](native-rotation-requirements.md).

### Kernel57 stock RFS file-open qualification

Stock vendor dispatch identifies RFS command 0x11 as file open. A new passive
receipt classified one read-only and one potentially modifying open request
after validating the wire lengths. It exposed no filenames, file contents
or raw request payload. The test sent no RFS reply. CP exited OFFLINE, on the
same boot with taint zero. ModemManager still detects no modem.

### Kernel57 GNOME rotated-output and logged-in sleep retest

The normal GDM touchscreen/OSK/PAM path entered Ubuntu GNOME. The original
portrait candidate passed three screen-off/on cycles with the same shell,
Mali renderer and KMS file. Its first quarter-turn exited while creating
the GPU program. The rebuilt provider-dispatch version completed 0°, 90°,
270°, 180° and 0° through Mutter while preserving the session. Each
transform matched the direct touchscreen's coordinate matrix. The shell
reported at least 60 KMS retirements in the test session.

The subsequent RTC suspend produced an approximately 24-second elapsed
entry/exit interval in the kernel. USB and Wi-Fi returned and the same
logged-in GNOME session remained on the same boot, with taint zero.
The immediate journal read timed out and the attempted post-resume touch
unlock did not complete. The trial rolled back the bridge and Xorg files.

In a separate logged-in kernel57 audio test, the internal microphone
recorded both speaker tones. The playback and capture pointers advanced,
with zero hardware-error growth and zero steady clipping. The initial
capture transient showed 201 clipped samples during its first 250 ms.

### Kernel57 rotated touchscreen and graphics default

Before the resize fix, a landscape touch at panel coordinate (310,705)
landed at X11 (1097,637) instead of near (2255,310). Those ratios match the
old portrait dimensions still used in Xorg's absolute input normalization.
The revised fbdev hook calls the exported Xorg desktop-dimensions update as
part of the resize. The test then injected touch into the real device
and an independent X11 client received it at the calculated target in
normal, left, right, inverted and normal configurations.

With the final binaries verified, default activation saved their hashes
along with the Xorg configuration. A warm reboot recreated the lease
and normal GDM touch/PAM login reached GNOME with Mali/KMS in use. All five
touch/orientation transitions passed again without kernel taint.

A same-boot X11 fixture measured mean CPU 16.74% through the legacy copy
path and 9.07% through direct KMS for three scripted window-move runs per
path. Each run observed 179 of 180 position changes. Both paths measured
17 ms median window geometry gaps. This is not an optical latency or FPS
measurement.

Two further RTC suspend trials recorded 23.48 and 23.56 seconds and retained
the same GNOME and KMS session. An injected swipe brought up the real PAM
lock prompt and hardware-style key input completed unlock. Fixed-location
OSK input was not reliable in that test. It requires a readiness-aware OSK
test before claiming touch-only unlock after power transitions.

After the warm reboot, nine samples over 93.47 seconds saw the same
GNOME process and KMS ownership, with no new kernel fault signature.
Three postboot DPMS off/on cycles retained Mali/KMS and a responsive
Mutter bus. The standard GNOME rotation-lock and automatic-brightness
settings accepted both values and were restored to their previous values.
The real SensorProxy reported accelerometer, ambient light and proximity
interfaces. These setting tests did not require external motion or shade.

A postboot RTC cycle lasted 23.93 seconds and the same GNOME process
retained KMS after wake. USB and Wi-Fi recovered. With the real
screen-lock prompt visible and focused, the readiness-aware touchscreen
test used the numeric OSK. It counted one inserted character per key,
preserved the numeric page and completed normal PAM unlock. It checked
that logind cleared LockedHint, the boot and Shell were unchanged,
no failed-session screen appeared and no new kernel fault was observed.

The default build also passed injected power-button events through the
real GPIO evdev device. A long press showed the Power Off confirmation,
which was cancelled. The next short press made the power-key service
request suspend. The RTC woke the same boot and GNOME/KMS process after
23.98 seconds with taint zero. USB and Wi-Fi returned. Wake was by RTC
during this test.

### APT compatibility and private fbdev on kernel57

A root APT simulation using the handset's current indexes selected 52
upgrades, including systemd packages, with no packages added or removed.
No Xorg, Mutter, GNOME Shell, GDM or PipeWire packages were selected.
The installed package audit showed the original rotation module and the
touch Clutter library in Ubuntu package paths.

After migration, dpkg verified the stock fbdev package and the active Xorg
process mapped its rotation driver from the private GPU prefix. The
handset passed touchscreen login, all four rotation/touch targets, and warm
reboot with default GPU output. The reboot retained normal touchscreen
login, three DPMS off/on cycles and a 23.95-second RTC suspend/resume with
the same GNOME/KMS process and zero taint. Orientation lock and ambient
brightness settings accepted both values and were restored. The acoustic
loopback detected both test tones, with no new PCM hardware errors. After resume, the
numeric OSK accepted each injected touch exactly once and completed PAM
unlock. The timing probe put the microphone clipping between 18.31 and
26.46 ms after the beginning of capture, with no steady clipping or new
kernel fault signature.

### Standard graphics and audio prerequisites on SM-G955N

On kernel57 the new AArch64 fixture reached the native DECON DSI/PRIME
preflight and exited with a missing Panfrost render node. The only DRM
device was the DECON display card. The GPU render and present stages and
normal GNOME Wayland login, rotation and suspend are open.

The actual PCM policy passed the extracted-method fixture. Kernel58 built
with the exact kernel57 configuration and feature patch set plus the new
ALSA scope patch. Its packaged image reused the verified kernel57 external
ramdisk and boot parameters. Initial TWRP access succeeded, but the USB
connection disappeared during BOOT backup. The incomplete backup cannot
be used. No BOOT write was performed and the kernel58 and stock ALSA
hardware trials are pending.

### DECON-card GBM qualification

The Panfrost fixture now exercises the display-file GBM setup used by stock
Mutter. It checks the Mesa renderer and draws to linear DMA-BUFs allocated
with the scanout usage flag. The ARM64 build with Ubuntu Mesa 25.2.8 headers
passed with warnings as errors. The simulated KMS presenter check passed and
the Python suite reported 155 tests with 9 skipped.

The Ubuntu ARM64 Mesa package contains `exynos_dri.so` and `panfrost_dri.so`.
The current DECON wrapper reports `g955n-decon`; whether stock Mesa can
automatically pair that DRM device name with Panfrost remains unverified.
The handset did not enumerate on the host during this continuation, so the
new mode and the #58 ALSA kernel were not tested on hardware.

### Kernel58 stock Ubuntu audio and current GNOME regression checks

Recovery ADB confirmed SM-G955N. The host verified fresh copies of BOOT,
RECOVERY, EFS, CPEFS, RADIO, MISC and PARAM against the device hashes.
The trial changed BOOT alone and verified its readback. Kernel58 then
booted with taint zero and reported the native RDMA0/WDMA1 ALSA guard.

The live guard denied opens on 38 built-in PCM, compressed and debug nodes.
An isolated trial loaded Ubuntu's ALSA SPA module and passed a simultaneous
speaker-playback and internal-mic capture test. The permanent launcher
initially rejected the marker under the mode-1777 runtime directory and
the deployment restored the previous audio stack. Moving the receipt to a
root-managed systemd state directory allowed the stock module to run while
preserving the strict path check and same-boot validation.

The permanent stock audio setup passed the same duplex test both immediately
and after a warm reboot. It detected both speaker tones in internal mic
capture, with zero steady-state clipping, hardware error growth, xruns or new
kernel fault signatures in the test. No recording was retained. The brief
cold capture transient remained, with 217 saturated samples between 18.75 and
26.92 ms after capture began on the post-reboot test. Subjective audibility
and voice quality were not measured.

The current GNOME X11 session passed GDM touch and OSK/PAM login after each
boot. Temporary monitor rotations exercised 0, 90, 270, 180 and 0 degrees in
Mutter and synthetic taps through the touchscreen evdev device reached the
expected X11 targets. An RTC-alarmed s2idle trial recorded 23.46 seconds
between kernel PM entry and exit, kept the same shell, KMS and boot, and
recovered USB and Wi-Fi. The GNOME lock screen accepted the touchscreen OSK
password and resumed the same session with zero new kernel fault signatures.

Both Panfrost modes reached the DECON DSI and PRIME capability checks on
kernel58 and returned status 3 because the kernel publishes no accessible
Panfrost render node. These checks do not qualify Panfrost panel output or
stock GNOME Wayland login, rotation or resume.

### SM-G955N Panfrost platform bring-up

A live read on kernel58 confirmed the Samsung kbase binding, the GPU register
window at 0x13900000, job/MMU/GPU interrupt indices 60/61/59, and CAL G3D clock
and power domain IDs 0x0b040004 and 0xb1380008. DECON reported a connected DSI
panel and PRIME import. Both Panfrost test modes returned status 3 because
the running kernel had no Panfrost render device.

Proposal 0057 applied to the kernel58 sources. The Exynos8895 clock object
and both SM-G955N DTBs compiled for ARM64. The normal DTB matched the existing
kernel58 artifact byte for byte. Checking the experimental DTB confirmed
unchanged GPU register and interrupt resources, lower-case standard interrupt
names, and phandles for the Hz clock, G3D power domain and BUCK6 supply.
The clock reports the CAL rate and exposes no rate-changing operation.

Unmodified Linux 6.18 built the ARM64 Panfrost driver objects and the
SM-G950F reference DTB. The reference DTB had a simple framebuffer and no
Panfrost GPU node. A separate compile attempt with those Panfrost sources in
the SM-G955N 4.4 tree failed on the kernel and DRM APIs. The baseline lacks
the modern I/O page-table interface, DMA reservations, DRM scheduler, GEM
shmem helpers and sync objects used by this driver. The platform proposal
therefore remains build-only. No Panfrost image was installed, and Panfrost
scanout and stock Wayland touch login, rotation and suspend remain untested.

### Linux 6.18 SM-G955N early boot probe

On the installed kernel58, the live device tree confirmed the low RAM banks
and the STM touchscreen at I2C address 0x49. WLAN reported carrier and PCI
ID 14e4:441f. ALSA reported the Exynos8895-Madera card. These observations
describe the working vendor kernel.

ARM64 Linux 6.18, the SM-G955N DTB, the uniLoader board profile and the
static initramfs probe built. The DTB has the SM-G955N model and the four
board keys, with two RAM banks taken from the live device. It describes
the inherited splash as simple-framebuffer. The Android image passed the
existing Samsung header, payload and model verification. Its 5,595,152-byte
size is below the 40 MiB BOOT limit. The loader contains the verified
kernel, DTB and initramfs. The uniLoader linker reports an RWX segment in
its bare-metal executable. The boot image has no internal-storage driver
and the probe mounts sysfs only.

The probe contains built-in Panfrost and simpledrm. The new board DT
provides neither a Panfrost GPU binding nor a native DECON pipeline.
A successful simple-framebuffer boot would only verify the early boot
handoff. GPU-to-DECON scanout, the stock Wayland session, touch login,
rotation, resume, audio and Wi-Fi remain to be qualified on Linux 6.18.

### First 6.18 handset trial and kernel58 restoration

The host verified full BOOT and six other raw recovery backups before the
trial. A BOOT-only write installed the 6.18 probe and passed payload
readback. The reported screen showed the Samsung Galaxy splash; there
was no observed initramfs success message. Without a second console,
the display alone does not identify where execution stopped.

Source inspection found that the 6.18 board profile had not registered
the Exynos8895 splash initialization callback. The loader main path
runs the board's early-init callback before initializing its framebuffer
console. The revised profile supplies the existing SoC initialization
routine. Its compiled object references that symbol and the new Samsung
image passed the same package verification. This follow-up image has not
been written to the phone.

On return to TWRP, the restore guard found EFS and PARAM hashes had
changed since the original baseline. A fresh verified recovery backup
showed six changed bytes in one 4 KiB block in each partition. The
EFS filesystem UUID and geometry matched. The trial receipt still
matched live BOOT and the other protected partitions matched the old
backup. The cause of the metadata differences was not established.

Restoring the original full BOOT against the freshly captured protected
baseline passed complete BOOT readback and protected hash rechecks.
After reboot, kernel58 reported taint zero, its same-boot stock audio
receipt existed, GDM was active and Wi-Fi reported carrier. No audio
capture was run after this rollback. Direct Panfrost output, stock
Wayland and the companion 6.18 hardware tests are still pending.

### Second Linux 6.18 handset trial and S2DOS03 preparation

TWRP verified fresh BOOT and protected backups. The image with the
corrected splash callback was written to BOOT and passed the payload
readback. The screen again stayed at the Samsung logo with no reported
uniLoader or initramfs text. After the owner returned to TWRP, a
read-only capture of /proc/last_kmsg identified the previous logging
kernel as 4.4.111-g955n-ubuntu-experimental. Neither the prior log nor
the recovery log contained the 6.18 version or probe marker. Recovery
reported MPON after manual reset and exposed no ramoops kernel-console
or dmesg record for the 6.18 attempt. These observations leave the
precise halt point undetermined.

The recovery recheck found four changed bytes each in one EFS and one
PARAM block relative to the pre-trial baseline. The EFS ext4 signature
and UUID matched. TWRP backups of both versions were retained.
Restoration used the verified current protected baseline and restored
the complete previous #58 BOOT image, with full readback and protected
partition hash checks.

Samsung's S2DOS03 register layout and board voltage constraints were
mapped to Linux 6.18 regmap regulator helpers. The ARM64 driver and
SM-G955N DTB compiled with the I2C, regulator and S2DOS03 options
enabled. Every specified board voltage maps exactly to a supported
selector. The PMIC and its parent I2C controller are disabled in this
DTB. No rail was switched during this test.

## SM-G955N Linux 6.18 initramfs checkpoint — 2026-11-23

- Recovery retained a calibration marker across a warm reboot. The first
  instrumented BOOT trial retained both uniLoader relocation markers.
- With the board init callback corrected, the panel showed
  `SM-G955N INITRAMFS OK - Linux 6.18.0`. TWRP recovered both the kernel
  version and the initramfs marker after a warm reset.
- The probe used a firmware framebuffer via simpledrm. Native Panfrost
  rendering, DECON DMA-BUF scanout, normal Ubuntu root boot, stock GNOME
  Wayland, touch, rotation, suspend, audio and Wi-Fi need validation on 6.18.
- The tested kernel logged PMU error -524 and pinctrl warnings. The next
  build enables the missing syscon implementation and awaits a device test.
- Restored the backed-up #58 BOOT partition and verified its full readback
  and the protected partition hashes through TWRP.

## Linux 6.18 PMU and pinctrl BOOT trials — 2026-11-23

- The first PMU/pinctrl image reached the probe and recorded
  `SM-G955N PROBE PMU: bound`. The recovered log contains no repeat of the
  earlier syscon or missing GPIO parent IRQ errors. A wakeup EINT
  device-link failure still appeared with the SoC bus as its supplier.
  Driver core was reassigning the initialized IRQ provider's consumers
  to its parent during binding, before the link creation check.

- The revised BOOT trial reached initramfs with the corrected firmware
  dependency handling. TWRP recovered intact PMU and ALIVE pinctrl binding
  markers and the GPIO input registration line. The targeted GPIO IRQ and
  device-link errors did not recur in the recovered log. Some RAM log bytes
  are corrupt, including parts of the VTS binding marker. Key input events
  and suspend wake remain separate tests.
- Verified the full #58 BOOT readback and preserved partition hashes in TWRP.

- The diagnostic image stops at initramfs. The installed Ubuntu root on
  internal storage requires SM-G955N UFS host and PHY support in Linux
  6.18. Panfrost-to-DECON scanout, stock GNOME Wayland touch login,
  rotation, suspend/resume, audio and Wi-Fi await normal Ubuntu boot.

## SM-G955N Linux 6.18 UFS trials — 2026-11-23

- The first image reached the UFS host and raised an SError during the
  legacy SMU register sequence. The program counter resolves to the
  write of the first protector range register in `exynos_ufs_config_smu`.
- The firmware-managed SMU path progressed to the initramfs on the second
  trial. UIC link startup timed out and no USERDATA block partition
  appeared. The working #58 kernel reports the UFS interrupt as edge
  triggered (GIC interrupt 366, SPI 334). The revised DT uses rising edge.
- The revised host skips the pre-v4 PWM divider read, follows the vendor
  clock-control setup, and propagates PHY preparation failures before
  issuing a UIC link command.
- The edge-triggered trial still timed out in UIC link startup. The next
  trial ran the vendor PCS table before the PMA reset sequence and
  reported two RX and two TX lanes. UIC command 0x16 still timed out.
  The intact status sample was IS=0x0, IE=0x470, HCS=0x8 and result=0x0.
  The initramfs recorded USERDATA unavailable.
- The last trial requested a reboot to recovery. The kernel reported
  that the restart failed. The candidate syscon software-reset handler
  uses the Samsung PMU SWRESET offset and awaits a device test.
- Recovered logs in TWRP and restored the hashed #58 BOOT backup.
- The device probe mounts USERDATA with ext4 `ro,noload`. Normal Ubuntu
  boot, Panfrost/DECON scanout, GNOME Wayland login, rotation, suspend,
  audio and Wi-Fi require separate runtime qualification on Linux 6.18.

## SM-G955N Linux 6.18 UFS clock fix and USB diagnostic trial — 2026-11-23

- The initial USB build reproduced the UIC timeout and recorded a zero
  UniPro frequency. The 6.18 UFS platform parser skipped the clock list
  when `freq-table-hz` was absent. The Samsung DT supplies two pairs
  even when it leaves rate scaling disabled.
- With the clock table and vendor parent/rate, the next trial recorded
  177666667 Hz, enumerated the embedded UFS LUN and its partitions, and
  mounted the installed Ubuntu USERDATA as ext4 with `ro,noload`.
  The expected hostname and init executable were both present.
- The PMU software-reset handler returned trial images to TWRP
  automatically. The first USB trial registered the ACM gadget in
  the kernel and failed to enable control endpoint ep0out. macOS
  did not enumerate the USB console during that trial.
- Booted the installed Ubuntu from the UFS USERDATA root read-write
  and verified systemd reached sysinit and basic.target. The runtime
  journal records the trial with `state=starting` and
  `multi-user=inactive` when its recovery timer fired. The same boot
  recorded network namespace service failures and UFS shutdown
  power-management errors. The timer requested a normal shutdown
  and the handset returned to TWRP.
- Follow-up USB trials applied the Samsung link clock request and
  orientation GPIO, then moved the ACM bind into initramfs configfs.
  The gadget bound to DWC3, but ep0out still timed out with DSTS
  0x520004 and USB2PHYCFG 0x40102400. The UDC reported not attached
  and the host received no native CDC ACM device. The same trial
  again mounted and identified USERDATA read-only and returned to TWRP.

## SM-G955N Linux 6.18 multi-user and DWC3 trials — 2026-11-23

- R12 and R13 booted the installed Ubuntu from the internal UFS USERDATA
  filesystem mounted read-write. The systemd journal recorded
  `multi-user.target` active at 212.008 and 184.055 seconds respectively.
  The trial scripts both recorded `state=degraded multi-user=active`
  and requested a graceful recovery restart. Both returned to TWRP
  without an on-device action.
- The namespace errors from e2scrub_reap and systemd-hostnamed persisted
  after enabling the kernel namespace and VETH options. The recovery
  log also captured UFS shutdown errors. Reaching multi-user proves the
  boot path and leaves those errors open.
- The working Samsung #58 and the trial had the same USB2 PHY
  controller configuration word, `0x40102400`. Moving PHY
  initialization before reset and preparing the primary free-running
  UTMI clock did not yield a Mac serial port. R14 captured
  `SETEPCONFIG` (command `0x1`) with `DEPCMD=0x401`, indicating that
  the command remained active. R15 used 64-byte USB2 EP0 packets and
  reproduced the same timeout. R16 confirmed the PHY was attached and
  matched the working reference period and PIPE register without
  completing the command.
- Matching Samsung's PHY clock and lane initialization stopped the EP0
  timeout in R17. The gadget bound, but macOS still saw no device. Samsung
  #58 recovery evidence showed the MAX77865 MUIC opening D+ and D- on
  shutdown and reconnecting them to the application processor on boot.
  With that USB2 route initialized in R20, macOS enumerated the serial
  port, the device reached the configured state, and the host read live
  kernel messages through the serial interface.
- R21 was built from patches 0001–0013. macOS enumerated the CDC ACM
  serial port and read 107763 bytes through the boot diagnostic protocol,
  including its end marker. In the same boot the installed Ubuntu
  reached multi-user.target at 196.165 seconds. The journal recorded
  `multi-user=active` and a read-write UFS root. It also recorded the
  remaining namespace failures. The handset returned to TWRP
  automatically after a normal shutdown.

## SM-G955N Linux 6.18 storage, namespaces and touchscreen — 2026-11-23

- R21 disabled `CONFIG_FILE_LOCKING`. It logged file lock errors and failures
  while entering private network namespaces. Ubuntu's systemd uses a POSIX
  lock on the socket holding the namespace descriptor. R22 and R24 built
  with file locking enabled.
- R22 enumerated the Mac USB CDC ACM port and streamed the complete initial
  kernel log. The trace captured OCS 7 for MODE SENSE(10) with a valid
  SCSI CHECK CONDITION response, sense key 5 and ASC 0x24. The 0014 patch
  uses the existing Exynos workaround to deliver that sense response to
  the SCSI layer. R24 built with it.
- R22 included the experimental UniPro Hibern8 result and AXI burst
  configuration. The serial device stayed enumerated after the initial
  log transfer. The handset screen showed filesystem unmount, then
  reboot.target and OCS 7 on START STOP UNIT (opcode 0x1b), with a SCSI
  CHECK CONDITION response. Its diagnostic console stopped responding
  and TWRP did not return in the seven-minute recovery window. The
  journal and kernel58 restoration could not be reached. R24 uses
  the R21 Hibern8 and AXI configuration.
- R24 also bundles the compile-checked STMFTS kernel and uniLoader
  proposals. Touch input, Panfrost and DECON scanout, stock GNOME
  Wayland login and rotation, suspend, audio and Wi-Fi on 6.18 remain
  to be verified on the handset.

### R24–R27 handset trials

- The recovered R22 journal confirmed a private network namespace with a
  working loopback device. Retained RAM showed a START STOP UNIT CHECK
  CONDITION response (Unit Attention, ASC 0x29) followed by a synchronous
  external abort and an init panic. R22 combined the Hibern8 indication
  proposal with an AXI burst change, so the trace cannot isolate them.
- R24 reached Ubuntu multi-user.target with a read-write UFS root at
  194.864 seconds, passed the private network namespace probe and showed a
  Ubuntu login prompt on macOS over USB CDC ACM. macOS also read the
  initial kernel log. The diagnostic reboot reached TWRP automatically.
  The panic and OCS 7 did not recur in the captured shutdown trace. UFS
  still reported Hibern8 enter (0x17) with UPMCRS 0 followed by a failed
  T_PEERDEVICEID MIB write during link recovery.
- R25 replaced the generic touchscreen probe sequence with the FTS8CD56
  reset and FIFO protocol. The controller reported chip ID 0x3670 and
  registered its STMFTS input device. It again reached multi-user.target,
  passed the namespace test and returned to TWRP. macOS received the
  login prompt. The Hibern8 error still reproduced on reboot.
- R26 again provided the macOS serial console, kernel log, Ubuntu login
  prompt and touchscreen device registration. The port stopped responding
  after the timed shutdown and the handset did not return to TWRP during
  the observed window. The shutdown trace needs recovery before assigning
  a root cause.
- Compared with the Samsung Exynos8895 path, Linux 6.18 also gates the UFS
  host immediately after Hibern8. Proposal 0064 leaves the clock available
  through the core's controller-stop operation. The R28 candidate builds
  with that change and the G3D power snapshot. Neither check has passed on
  the handset yet.
- The working Samsung kernel routes S2MPS17 accesses through ACPM. The
  Exynos8895 firmware channel-count field and mailbox doorbell layout
  differ from the GS101 configuration in 6.18. The loader snapshot only
  records the inherited rail mode and voltage selectors. Native Panfrost,
  DECON PRIME scanout, physical touch login in GNOME Wayland, rotation,
  suspend, audio and Wi-Fi remain unqualified on 6.18.

### R26 shutdown trace and R29 follow-up

- Manual recovery of R26 confirmed that it reached multi-user.target and
  passed the private network namespace test before reboot.target.
  Retained RAM recorded a synchronous external abort and PID 1 panic.
  The captured instruction words match the R26 BOOT image. A rebuild
  matched 64 bytes around both the fault and return addresses, locating
  the abort at the HCI_CLKSTOP_CTRL read in exynos_ufs_ctrl_clkstop,
  called by exynos_ufs_setup_clocks during shutdown. This is the late
  clock callback, after the core stops the link and the variant isolates
  the PHY.
- Proposal 0065 skips just the inaccessible vendor register writes and
  reads when shutting down the Exynos8895 with the link already off.
  R29 builds this guard alongside the native Hibern8 status and clock
  changes. Its loader link was checked for an actual call to the G3D
  snapshot routine before packing BOOT.

### R28 through R36 storage and Panfrost trials

- R28 reached multi-user.target and passed the private network
  namespace exercise. Recovery captured a successful UniPro Hibern8
  completion and a subsequent synchronous external abort during system
  shutdown. The faulting instruction is the same HCI clock-stop read as
  in R26. Retaining clocks across Hibern8 entry alone did not address it.
- Mac USB serial read the R29 early kernel log. uniLoader reported the
  firmware's BUCK6 control and voltage selectors and LDO9 control.
  The PMU reported G3D status 0xf at handoff. This establishes inherited
  power state for that boot. It does not exercise GPU rendering.
- R29 reached multi-user.target at 194.490 seconds on the installed
  UFS root and passed the network namespace test. macOS received the
  kernel log and ttyGS0 login prompt. It automatically returned to TWRP.
  The retained shutdown record reached Restarting system with command
  recovery and contained neither the prior UFS abort nor the init panic.
  The legacy kernel-evidence service still timed out during boot.
- R30 and R31 repeated the read-only UFS check. Both captured successful
  native Hibern8 indications and automatically returned to TWRP. R31
  confirmed that the active PLL is at offset 0x0140 rather than 0x0120.
  The latter is the switch mux in this register layout. The live PLL
  word 0xa0a00412 yielded 260 MHz from the 26 MHz oscillator.
- R32 registered the G3D clocks and detected Mali-G71 (ID 0x60a0) with
  Panfrost at 260 MHz. The kernel registered the Panfrost DRM device and
  returned to TWRP automatically. This probe uses inherited firmware
  power and a dummy regulator. It does not qualify regulator control,
  DVFS, DECON scanout or a stock Wayland desktop.
- R33's render diagnostic selected the correct sysfs driver but omitted
  the dri directory in the device path. R34 corrected the path and
  returned to TWRP after the render probe exceeded its initial deadline.
  R35 added progress logging and a longer bounded test.
- R35 opened the render node and loaded EGL and GBM, then hit the
  90-second deadline before a GLES context was current. Its retained log
  recorded a successful Hibern8 completion and normal recovery reboot.
- R36 opened the Panfrost render node, queried GPU model 0x60a0 using
  the DRM ioctl, and allocated and released a GEM buffer. It loaded
  EGL and GBM but timed out before gbm_create_device returned. The
  Mesa shader and pixel check therefore remains unqualified.

### R37 boot timing and R38 high-speed trial

- The working #58 measured 3.460 seconds in the kernel and 6.334 in
  userspace, with a 9.794 second total. It reached graphical.target at
  6.050 seconds in userspace. Its UFS link used HS-B gear 3, two lanes.
- The previous 6.18 R29 reached multi-user.target with 35.900 seconds
  in the kernel and 158.651 in userspace. It used PWM gear 1, one lane.
  R37 kept that link mode, used quieter console output and enabled the
  USB host acknowledgement. The 6.18 kernel stage dropped to 23.797
  seconds and userspace took 159.195 seconds, totaling 182.993 seconds.
  Mac USB diagnostics, the ttyGS0 login prompt, the private namespace
  check and automatic TWRP return all passed in R37.
- R38 tested board HS-B gear 1 tuning in a read-only image. It did not
  expose USB, so neither speed nor the cause of the failed boot could
  be measured. The default mode remains PWM. The module trial starts
  USB diagnostics before invoking the experimental UFS calibration.
- The asynchronous kernel evidence unit passed systemd-analyze verify.
  Its on-device boot timing and the optional Mesa syscall trace are
  qualified separately.

### R41–R44 high-speed Ubuntu boot and Mali-G71 rendering

- R38's warm trace recorded a completed PA_PWRMODE UIC command followed
  by a missing standard power result. Cleanup then took a synchronous
  external abort at the vendor clock-stop register. The native UniPro
  result is checked before accepting the new link state.
- R41 reported successful PA_PWRMODE confirmation and indication, both
  receive lanes locked, and HS-B gear 1 with two lanes. It checked
  the installed ext4 Ubuntu root with `ro,noload` and completed an
  8 MiB direct USERDATA read. It returned to TWRP automatically.
- R42 mounted the installed Ubuntu root read/write and reached
  `multi-user.target` in 7.180 seconds in systemd's startup summary
  (2.513 kernel, 4.667 userspace). R29 on the same handset reached the
  same target in 194.552 seconds (35.900 kernel, 158.651 userspace).
  These timings begin at the Linux kernel and exclude the Samsung
  bootloader, host interaction and graphical login. The Mac USB
  login prompt and private network namespace check passed. The
  asynchronous evidence collector completed within the boot. The
  device shut down and returned to TWRP automatically.
- R43 opened the Mali-G71 render node and submitted Mesa jobs. At
  timeout the MMU had a pending interrupt (raw 0x1, mask 0) and the
  shader, tiler and L2 were powered. This build omitted CONFIG_PM, so
  the initialization normally repeated at runtime resume had never
  enabled the MMU interrupts.
- R44 enabled the MMU interrupts during probe. The same Mesa GLES
  draw produced the expected triangle and background pixels on the
  Mali-G71. The check renders to an off-screen buffer. DECON scanout,
  stock GNOME Wayland, screen rotation, suspend/resume, audio and
  Wi-Fi still require their own 6.18 tests.

### R45–R48 persistent Ubuntu and display buffer qualification

- R45 reached `multi-user.target` from the installed ext4 root in
  7.069 seconds (1.643 kernel, 5.426 userspace). No USB command was
  needed to start UFS. The Mac USB console accepted an Ubuntu login
  and remained available with the kernel running. R45 rebooted into
  the preserved TWRP on request from that console.
- R46 rendered the test shader on Mali-G71 into a native-size 1440×2960
  linear ARGB8888 buffer at pitch 5760. Expected foreground and
  background pixels were read back and the exported DMA-BUF was
  imported through an independent Panfrost DRM file. The scanout
  target remained the firmware framebuffer during this check.
- R46's display snapshot showed the 1440×2960 frame on DECON0 window 5
  with hardware channel selector 5. The Samsung channel routing table
  maps selector 5 to G0. The revised snapshot uses that mapping and
  records both the latched and programmed DMA addresses.
- R48 confirmed the G0 IDMA register bank at 0x128b1000. Its latched
  and programmed base addresses both matched the inherited framebuffer
  at 0xcc000000. The source and active image were both 1440×2960.
  The linear DMA-BUF test passed again. The installed Ubuntu reached
  `multi-user.target` in 8.287 seconds and Mac USB console login worked.
  The handset was left booted on 6.18 with no timed recovery.
- R48 still used simpledrm for panel output. The CPU feature variation
  messages and the missing native Mali regulator remained. There was no
  ALSA card, sleep interface or WLAN PHY. Native DECON PRIME scanout,
  GNOME Wayland login and rotation, suspend/resume, audio and Wi-Fi
  remain open for 6.18.

### R49–R50 native hardware services and Ubuntu package maintenance

- Linux 6.18 R49 exposed USB CDC Ethernet and the authenticated ACM
  serial console together. On the installed Ubuntu, systemd-networkd
  configured the USB link and the Mac authenticated over SSH.
- The Exynos8895 RTC registered as `/dev/rtc0`. Its initial calendar
  was invalid. After initializing the UTC date through the standard
  RTC ioctl, the sysfs date and time matched and `rtcwake -m on`
  observed an alarm interrupt while the system was awake. The RTC
  retained its UTC time over the warm boot after the upgrade.
- Ubuntu udev tagged STMFTS as a touchscreen and tagged the GPIO keys
  device for logind's power-switch handling. PipeWire and WirePlumber
  ran with the stock plugin path. The session had only a dummy sink,
  since R49 did not publish an ALSA card.
- The modified package-owned Clutter library was restored from the
  version-matched Ubuntu stock backup. `dpkg --verify` passed for
  `libmutter-14-0:arm64`. The installed 6.18 kernel evidence service
  completed, and the vendor hardware service condition skipped on 6.18.
- APT refreshed the signed Ubuntu Noble, Noble Updates and Noble
  Security repositories through USB Ethernet and a temporary TLS
  relay. The real upgrade completed with 52 packages updated, zero
  installed and zero removed. The BOOT partition hash matched before
  and after the upgrade and the normal reboot. Subsequent
  `apt-get check`, `dpkg --audit`, Clutter package verification and
  a repeat upgrade simulation passed. No updates remained in the
  tested indexes. The graphics and audio daemon packages did not
  receive new versions in this batch.
- R50 registered the MAX77865 battery through the standard power
  supply class. The USB-powered sample showed presence, 99 percent
  charge and 4.345781 V. UPower reported the corresponding battery
  and matched the capacity and voltage. This qualifies battery
  telemetry. Charger control and charging-state reporting are
  separate; the driver reports an unknown charger state.
- R50 retained the updated Ubuntu packages, passed the authenticated
  USB console and Ethernet checks, and repeated the Panfrost linear
  DMA-BUF render/reimport test. Native DECON, GNOME Wayland,
  suspend/resume, the onboard WLAN and LTE, IIO sensors and actual
  speaker/microphone PCM still need 6.18 integration and tests.

### R51 graphical boot and WLAN port preparation

- R50 booted to multi-user by command-line override, and simpledrm
  had registered a framebuffer console without exposing `/dev/fb0`.
  R51 enabled the framebuffer character device and selected the
  graphical target. Two local vendor GDM dependency links were moved
  to a root backup on the test installation. GDM then ran the Ubuntu
  Xorg greeter, and its framebuffer showed the password prompt.
- The test authenticated through GDM and observed the Ubuntu user's
  active seat0 Xorg session and GNOME Shell process. Mac USB Ethernet
  and serial disappeared after that observation. Continuous display
  output and touch login remain unqualified. The Xorg fallback is
  separate from native DECON and Wayland.
- The working vendor log selected `bcmdhd_sta.bin_b0` and
  `nvram.txt_r02j_b0`. The R51 handset's own firmware, calibration
  and CLM files were staged locally under the brcmfmac B0 names
  without publishing the bytes.
- The R52 and R53 ARM64 boot images were built, including the
  Exynos8895 root-port module. R53 also built cfg80211 and brcmfmac
  with BCM4361 PCIe support. Neither image was flashed after the
  handset stopped enumerating on the Mac, including in recovery.
  PCIe link, BAR assignment, firmware boot, NetworkManager association,
  reconnect after reboot and Wi-Fi-only APT remain unverified.
- The Samsung audio path uses ABOX DMA and the CS47L93 codec on SPI.
  The SM-G955N sensor and GPS path uses a BCM4773 hub in SPI mode 3.
  The existing Linux SSP driver targets other hubs and sets SPI mode 1;
  its presence alone does not qualify the Samsung sensor path.

### R53–R58 Exynos8895 WLAN qualification

- R53 ran Ubuntu to multi-user with the USB serial login prompt and
  authenticated SSH on macOS. The WLAN controller first failed with
  `-EBUSY` because the platform driver and DesignWare both requested
  the ELBI register range. After removing the duplicate request,
  the BCM4361 (PCI ID 14e4:441f) enumerated on a Gen1 x1 link.
- R54 and R55 showed why the initial BAR layouts failed. The controller
  exposes a 4 MiB CPU aperture, and the generic bridge sizing still
  requested 6 MiB after reducing the TCM span to 3 MiB while retaining
  a 4 MiB allocator alignment. The Samsung layout uses a 3 MiB TCM
  window and an outbound alias for the control registers.
- R54 reached an Ubuntu GNOME desktop with the supplied Xorg framebuffer
  session. After keyboard authentication, the active seat0 session, Mac
  SSH and USB gadget state remained stable through eight samples over
  41 seconds. A screenshot showed the desktop. The prior R51
  journal contained userspace session teardown, and no previous-boot
  kernel entry identified a USB fault. The disconnect did not recur
  during the R54 test.
- The R54 system exposed neither an ALSA card nor an IIO sensor. PipeWire
  offered Dummy Output. Linux 6.18 has a CS47L93 codec driver, but the
  phone still needs its SPI board wiring and the Exynos8895 ABOX PCM path.
  The BCM4773 sensor hub also needs a compatible SPI mode 3 driver.
- R56 sized the upstream bridge window to 4 MiB. The config page at
  the end of that aperture still prevented allocation. R57 mapped
  CFG0 through the host-owned aperture and assigned the TCM BAR at
  `0x11800000–0x11afffff` and the control CPU BAR at
  `0x11b00000–0x11b07fff`, translated to PCI address `0x11c00000`.
- The initial firmware aliases on the target were empty. Installing
  the handset's own matching Samsung B0 firmware, calibration and CLM
  blob started brcmfmac and created `wlp1s0`. The Ubuntu
  `wireless-regdb` package supplied the signed regulatory database.
  NetworkManager found access points on 2.4 and 5 GHz and connected
  with an existing profile. After reboot, udev loaded the modules and
  NetworkManager reconnected automatically.
- An authenticated SSH session over Wi-Fi unbound the USB gadget.
  All Ubuntu mirror routes used `wlp1s0`, and APT updated the
  noble, noble-updates and noble-security indexes successfully over
  HTTPS. The cable remained attached, and USB data was restored
  afterward. Optional Wi-Fi Direct interface creation and the firmware
  roaming trigger still report errors.
- R58 booted to the graphical target, initially reconnected Wi-Fi and
  registered the codec and sensor hub SPI masters at `0x10460000`
  and `0x108c0000`. The login test established an active Ubuntu
  seat0 GNOME Xorg session. At the next check, during a launch of
  GNOME Settings, both IP paths stopped responding. The Mac still
  enumerated the USB gadget and reported Ethernet carrier, but the
  serial shell returned no login prompt. This reproduces a loss of
  access after desktop login without identifying the underlying
  fault. The Settings window, speaker, microphone and sensor
  readings remain unqualified.

### R59 transport fault isolation

R58 has `CONFIG_SUSPEND` disabled. The recorded loss of both IP paths
and the serial prompt occurred after the desktop session started.
The Mac still saw the USB device during the incident. The failing component
remains undetermined.

The R59 diagnostic uses proposal 0080 and
`config/mainline618-transport-evidence.fragment`. The initramfs puts
`scripts/boot/mainline618-transport-evidence.sh` at
`/bin/g955n-transport-evidence`. The `g955n.transport_evidence=1` switch
starts the recorder from multi-user.target. It writes a heartbeat before
querying device state and limits the session to 60 samples in the verified
16 KiB pmsg region. TWRP can read this region with
`scripts/read_mainline_boot_trace.py --save`. The kernel panic record
retains its separate 16 KiB area.

The first comparison boots to multi-user with on-board WLAN modules
blacklisted for autoload. Start the GDM framebuffer session over USB and
compare it with a second run that loads PCIe and brcmfmac and connects
Wi-Fi before starting GDM. Monitor USB serial and SSH independently.
Hardware qualification requires a recovered trace and a repeatable
difference between the runs.

The diagnostic image uses `softlockup_panic=1 panic=0` so a detected
soft lockup leaves a stack trace for recovery. This is a trial boot
policy. Hung-task reporting stays nonfatal.

The host collector now accepts the observed 6.18 G955N release and serial
names. The regression tests simulate USB loss during capture, verify
continuation over the pinned Wi-Fi route on the same boot and reject a
replacement boot. Live transport failure remains a separate test.

### R58 incident and R60 memory reservation

After the owner's reboot, systemd-pstore exposed the R58 dmesg record.
It captured an ARM64 asynchronous SError (ESR `0xbe000000`) on CPU 1
followed by a kernel panic. The exact R58 vmlinux places the PC at
`clear_page+0x34` and the return address in `get_page_from_freelist`.
The caller's register and instruction sequence reconstruct the page
address as `0xffff000050144000`, physical `0xd0144000` on this handset.
The offset in the recovered, partially corrupted x0 register agrees
with the page-zeroing loop.

R58's live memory map includes that page in System RAM. Samsung's board
tree and vendor-kernel log identify a 20 MiB secure camera reservation
starting at `0xd0000000`. R60 has the same R58 kernel, modules, command
line and initramfs. Its device tree adds only the corresponding
`reserved-memory` node with `no-map`.

On the handset, R60 reported the whole region as non-reusable and
excluded it from the linear map. GNOME started after GDM authentication,
the Wi-Fi panel launched in GNOME Settings, and a 512 MiB anonymous-memory
test completed with all sampled pages intact. Eight paired SSH samples
over USB Ethernet and Wi-Fi spanned approximately 59 seconds after login.
The kernel journal contained no SError or panic during that test.
APT then succeeded over Wi-Fi with the USB data gadget unbound.

### R60 transport soak

Paired authenticated SSH checks confirmed the same boot ID, configured USB
UDC and active NetworkManager Wi-Fi client. The handset associated on
5745 MHz, and the GNOME session locked normally while both transports
remained accessible. The test included a 512 MiB anonymous-memory hold
and simultaneous 64 MiB transfers with matching SHA-256 over both links.
The test ran for 20 minutes and 6 seconds, with 58 successful samples
per link. Independent link-event observers recorded no interface
changes during the final approximately 15 minutes. NetworkManager
recorded no post-association state transition for wlp1s0. No
SError, panic or lockup signature appeared in the end-of-run log.

### R61 audio and sensor prerequisites

The R60 Ubuntu packages include PipeWire, WirePlumber, ALSA UCM and
iio-sensor-proxy. The running kernel has no ALSA sound card or IIO
devices, so PipeWire offered Dummy Output. R61 builds the standard
Madera SPI and CS47L92/93 codec modules and the native IIO core.

Samsung supplies the CS47L93 codec from S2MPS17 LDO32 and LDO33. The
BCM4773 hub uses LDO38 on the Korean board. The trial validates the
Exynos8895 ACPM AP channel layout before enabling a root-only read of
the S2MPS17 revision and those rail control bytes. The query submits
firmware register reads and respects both queue bounds and ownership.

On R61 the handset returned seven ACPM AP channels and a three-slot,
16-byte polling PMIC channel. S2MPS17 reported revision 2. LDO32 was
enabled at its 1.8 V selector. LDO33 and LDO38 retained their 1.2 V and
1.8 V selectors with their enable bits clear. Linux loaded the codec
and IIO modules. The device list still had no ALSA card or IIO sensor.

R62 exposes those three board rails through the Linux regulator
framework after checking the PMIC revision and all three programmed
voltage selectors. Enable and disable operations modify only the mode
bits. The CS47L93 SPI node references the two codec supplies. The
kernel also builds the ALSA sequencer that the Ubuntu modprobe rule
loads alongside `snd`.

R62 exposed all three regulator devices, and Ubuntu's normal sound
module command succeeded with the sequencer available. The codec
returned ID `0x3138` at 25 MHz and again in the R63 1 MHz comparison.
R64 kept the R62 kernel, modules and normal SPI frequency and applied
the stock Samsung MISO feedback delay. The live SPI device bound to
Madera and identified CS47L93 silicon revision 1. The platform
`cs47l92-codec` component also bound, and PMIC readback showed LDO33
enabled with its original voltage selector.

GDM, USB Ethernet and Wi-Fi remained active in R64. The codec reported
a missing MCLK2 32 kHz source. The handset still has no ALSA sound card,
and the BCM4773 driver and IIO sensor readings remain open. The R64
test loads ACPM and Madera explicitly during qualification.

### R66 through R68 graphics and peripheral qualification

R64 GDM reported llvmpipe. Ubuntu's stock Xorg modesetting/glamor
driver and Mesa's Exynos KMS render-only alias selected the Mali-G71
Panfrost render node after using the canonical DRM device path acquired
by logind. R66 kept the configuration across boot with
`g955n.desktop=1 g955n.desktop_accel=1`. The GDM greeter and the GNOME
Xorg user session both reported `Accelerated: yes` and `Mali-G71
(Panfrost)`. GNOME Shell held the Panfrost render device open. An
automated keyboard login reached the desktop. The default display
still uses simpledrm with a copy into the firmware framebuffer.

R64 and R66 ran `apt-get update` with strict error handling and
`apt-get --with-new-pkgs upgrade` against the official Noble archives.
APT found no pending upgrades and `dpkg --audit` reported no issues.
R64 retained its BOOT hash across the commands. No GNOME, Mesa or Xorg
packages were replaced or held for this configuration.

R67 reserved the 32 MiB DECON pool after encoding its alignment with
the reserved-memory address cell count. The on-device probe switched
the inherited G0 plane to that DMA allocation and confirmed both the
new address latch and the return to the firmware framebuffer.

R68 allocated a contiguous linear ARGB8888 DMA-BUF from the standard
CMA heap, rendered to it through EGL on Panfrost, then submitted that
same FD to the DECON G0 diagnostic. No pixel readback or copy was used
for this submission. The driver waited for the producer, confirmed the
new address latch and restored the firmware framebuffer. GDM and the
GNOME Xorg login still selected Panfrost afterwards. The diagnostic
does not register a KMS connector and is not part of GNOME's regular
frame presentation. Native Wayland and desktop zero-copy remain open.

R67 and R68 read S2MPS17 RTCBUF as 0x45 on the correct PMIC page with
the Samsung bit 2 enabled. The CS47L93 component binds, but the codec
MCLK2 input and ABOX PCM path remain unverified and ALSA lists no sound
card. Stock boot evidence reported Android board revision 10. The
BCM4773 wake request still timed out with the revision 10 configuration,
so IIO measurements and GNSS from this hub were not available.

### R68 desktop measurements

R68 repeated the strict official archive update and real APT upgrade
over the Wi-Fi default route. There were no pending upgrades, and
`dpkg --audit` produced no output. GDM and NetworkManager remained
active. The GNOME Xorg session listed the stmfts input device.

In the same session, a 720×720 `glxgears` workload with vblank limiting
disabled measured 724 frames/s and 55% client CPU with Panfrost. Forcing
llvmpipe for the test client yielded 115 frames/s and 255% client CPU.
These figures measure the test client, without desktop drag latency
or physical refresh rate. The kernel logged `DATA_INVALID_FAULT` and
`TILE_RANGE_FAULT` after starting the user GNOME session. The session
remained reachable and the later rendering test completed. The
faulting client and trigger have not been isolated.

### R69 native DRM/KMS and fault attribution

The SM-G955N exposed a connected DSI-1 DRM output at 1440×2960.
A Mesa GBM test selected Mali-G71 Panfrost, rendered into linear DMA
buffers allocated through the DECON DRM card, and completed 12 page
flips without a CPU pixel transfer. The driver preserves inherited
panel timings and acknowledges page flips after the address latch.
Native panel power and periodic hardware vblank remain separate work.

The unmodified Ubuntu GDM Wayland session displayed the user chooser
on this output. GNOME Shell opened both the DECON KMS card and the
Panfrost render node, and a read-only snapshot of the active KMS
framebuffer matched the greeter. The user's saved Xorg session
selection was still active at this checkpoint.

The Panfrost fault log identified both Xorg and GNOME Shell as
submitters. Errors included `DATA_INVALID_FAULT`, `TILE_RANGE_FAULT`
on R68 and `JOB_BUS_FAULT` on R69. Submitting tasks were identified
without attributing the hardware fault to a particular Mesa feature.

R69 found all three matching Calliope firmware files in the handset's
read-only SYSTEM partition, staged them in Ubuntu's firmware directory
and compared each file against its source. No ALSA card was exposed.
The BCM4773 revision 10 electrical wake test again timed out, with
no IIO measurements available.

### R70 stock Wayland, touch and suspend trial

With the R70 boot options `g955n.desktop=1 g955n.desktop_accel=1
g955n.desktop_wayland=1 g955n.panfrost_noafbc=1`, the handset
automatically registered DECON before GDM started. The Ubuntu account
session preference was changed to the standard Ubuntu Wayland session
through AccountsService. Both the Wayland greeter and the authenticated
Wayland user session opened the DECON KMS card and Panfrost render
node. The active DRM CRTC used the fixed 1440×2960 DSI mode.

An injected event through the stmfts input device selected the account
and brought up the password field. The screen keyboard toggle appeared
enabled, but the keyboard did not appear when the field was touched.
Authentication completed through a temporary uinput keyboard. After
login, a touchscreen drag moved the Terminal window. Snapshots of the
active KMS buffer confirmed its new position, and sampling the CRTC
showed multiple framebuffer IDs during the drag. No GPU job fault was
seen in the recorded R70 login and drag interval with AFBC disabled.
Longer testing is required to determine whether AFBC triggered the
R69 faults.

The R70 kernel exposed freeze and s2idle, and the RTC alarm was armed
and observed to expire while awake. The systemd suspend job remained
guarded by the 4.4-specific WLAN and display properties. A direct
RTC-timed freeze then interrupted both USB and Wi-Fi. A completed
resume of that boot could not be verified. The systemd guard remains
in place.

### R70 through R72 suspend and touch login

After reboot, the archived R70 ramoops trace showed s2idle entry,
UniPro Hibern8 completion, then a synchronous external abort in
`exynos_ufs_ctrl_clkstop`, called by `exynos_ufs_setup_clocks`.
The trace had partial corruption but preserved the function names
and call order. R71 deferred accesses to the vendor HCI registers
while the Exynos8895 PHY was isolated. The host completed suspend
unwind on the same boot after the next device reported a failure.

R71 independently reproduced a BCM4361 firmware timeout waiting
for a PCI D3 reply. After temporarily releasing that driver, a
14-second RTC-timed freeze completed on the same boot. The stock
systemd suspend path also completed with the same pre/post policy.
NetworkManager reconnected without user input. R72 staged the
opt-in policy at boot with `g955n.desktop_suspend=1`. Two normal `systemctl suspend`
requests completed about 17 and 19 seconds of s2idle with RTC wake
on the same boot. GNOME, USB Ethernet and Wi-Fi remained available.
After the second resume, DECON displayed the GNOME lock screen.
The stock screen keyboard accepted touch input and returned the
same Wayland session to the desktop. Hardware button wake was not
exercised.

On R70, R71 and R72 the stock GDM account picker accepted a touch.
Swiping up from the bottom screen edge opened the stock screen
keyboard. The test opened the numeric layout and submitted the
existing credential using touchscreen events only. PAM started
the ordinary Ubuntu Wayland session on the DECON KMS card and
Panfrost render node. One Panfrost `JOB_BUS_FAULT` was logged on
R71 after login despite AFBC being disabled.

The BCM4773 response was already high before the wake request.
R72 followed the downstream wake sequence and checked one SSI
read header. The header was `ff ff`, which did not qualify as
a device response. No IIO sensor data was registered. The three
Calliope firmware files remained present, and no ALSA audio card
was exposed.

### R73 through R79 Bluetooth, sensor and audio bring-up

The R73 SM-G955N kernel attached `hci0` on the board's
`10830000.serial` UART using `hci_uart_bcm`. The controller answered
with chip ID 131 and ROM build 0000. Ubuntu's BlueZ exposed a powered
adapter and started discovery, with no peer detected during that
sample. The same R73 boot completed an RTC-timed 18-second s2idle
cycle with Bluetooth active. The ROM address differs from the EFS
factory address. A manual address change worked once, but repeated
boot-time trials hit an HCI timeout while reconfiguring the
controller. The candidate uses ROM initialization, without the
experimental address service or either unqualified HCD variant.
Pairing and radio traffic still require qualification.

On R75, the BCM4773 responded to the wake sequence. The optional
GNSS GPIO step reached SSI after GPIO direction readback was added.
The SSI header changed from `ff ff` on R72 to `00 00` with the
Samsung MISO pull-down. The R77 diagnostic checked the separate
hardware receive-ready signal and observed no assertion within
250 ms. That trial exposed no IIO sensor measurements or GNSS fix.

The R75 and R77 audio diagnostics found ABOX already powered
(PMU `0x3000f`, CA7 `0x10010000`). The inherited ABOX clock
registers were PLL `0xa02d0110`, AUDIF `0x17` and UAIF0 `0x1`.
The CS47L93 driver still reported missing MCLK2, and Linux showed
no ALSA card. Speaker and microphone operation remain unverified.

On R77 the stock Ubuntu network profile reconnected, the USB
serial gadget and RFCOMM/BNEP modules were present, and a strict
APT index refresh reached all three Ubuntu suites over `wlp1s0`.
The APT upgrade simulation showed no pending changes and
`dpkg --audit` was clean. The same boot exposed a touchscreen
regression: GPIO direction readback rejected the preconfigured
interrupt mux and `stmfts` could not claim its interrupt.

R78 restored the stmfts interrupt. Touchscreen events selected the
account, opened the stock screen keyboard and authenticated the
Ubuntu Wayland session. GDM and GNOME Shell each opened the DECON
KMS card and Panfrost render node. The active mode was 1440×2960.
macOS read the Ubuntu login prompt over USB serial. An RTC-timed
s2idle cycle resumed on the same boot after 15.4 seconds, with
Bluetooth still powered and Wi-Fi returning to connected. The
screen remained blank until a normal Mutter power-on request.
After that request, stock GNOME accepted touchscreen keyboard
input and unlocked the same Wayland session. Boot diagnostics
still included the reported STMFTS controller error events,
UFS DME setup warnings and Wi-Fi roaming and P2P failures.

R79 added the AES provider for Bluetooth LE SMP. The running
kernel exposed `cmac(aes)` and `ecdh-nist-p256`, without the
R78 CMAC allocation error. BlueZ started an eight-second
discovery session and reported eight nearby adapters or devices.
No pairing or profile connection was attempted. Wi-Fi reconnected
and GDM used the active 1440×2960 DECON CRTC on that boot.

### R80 codec clock and GTK 4 rendering

The R80 handset reported S2MPS17 RTCBUF status `0x45`, and the
CS47L93 Madera driver identified silicon revision 1 without the
previous missing-MCLK2 warning. The new clock provider identifies the
enabled output as 32.768 kHz. No physical frequency measurement or
ALSA PCM verification was performed. The device still lists no ALSA
card, so ABOX playback and capture remain outstanding.

System Monitor and Files showed faint or missing text with GTK 4.14's
default NGL renderer on the Ubuntu Mesa 25.2.8 Panfrost stack. An
independent GTK 4 fixture reproduced the result with opaque CSS
colors and explicit black text. Its title sample contained zero dark
text pixels with the default backend and about 520 with either
llvmpipe or Cairo. The pane rendered correctly when the same fixture
used the legacy GL renderer on Panfrost. Removing the global Mesa
driver-name override, forcing GLES, and testing Panfrost sync,
linear textures, nofp16 and nocrc did not fix the default renderer.
The kernel reported Panfrost job faults during the diagnostic
interval. The specific shader or blend state responsible is not
identified.

System Monitor, Settings and Files all drew readable windows with
legacy GL and held the Panfrost render node open. The manually
qualified session policy is `GSK_RENDERER=gl` under the desktop user's
`environment.d`. It also updates the current D-Bus and systemd user
activation environment. A process that already inherited the old
environment needs to be reopened from the new session environment.
The System Monitor-only Cairo launcher was removed. The graph interval
read back as 100 ms.

The previous Terminal font name, Ubuntu Sans Mono, resolved to
proportional DejaVu Sans on the handset. The default Terminal profile
now uses installed DejaVu Sans Mono 10 and opens at 64 columns.
A real new Terminal window showed the narrower geometry and font.

A subsequent normal reboot changed the kernel boot ID. The stock GDM
on-screen keyboard started the regular Ubuntu Wayland session. Both
GNOME Shell and the user manager inherited `GSK_RENDERER=gl` without
an environment override in the launch commands. Touching the stock
app-grid icons opened System Monitor, Settings and Terminal. The
desktop Home icon opened Files. System Monitor, Settings and Files
had visible text and controls and held the Panfrost render node.
Two framebuffer captures showed changes inside the System Monitor
graph area, and its configured sampling interval was still 100 ms.
The new Terminal's PTY measured 24 rows by 64 columns and the active
profile still selected DejaVu Sans Mono 10. The kernel also logged
two Panfrost `DATA_INVALID_FAULT` events attributed to GNOME Shell
during the same boot.

### R80 and R81 Korean input, calendar and Panfrost fault recovery

Ubuntu's Korean language packs generated `ko_KR.UTF-8`. Noto CJK
fonts displayed Korean in a real GTK 4 window. The GNOME input
source list retained English and added the two-set IBus Hangul
engine. The language packs also make the Korean desktop locale available.

On the stock Noble engine, the real GNOME screen keyboard produced
`ㅎㅏㄴㄱㅡㄹ` from the same key sequence that an evdev keyboard composed
as `한글`. The [upstream keycode-zero fix][hangul-osk-fix] was applied to
the pinned 1.5.5 source. The user IBus service registers the rebuilt
engine ahead of the system component and uses Ubuntu's GNOME Shell
and GDM. Both the screen keyboard
and an evdev test keyboard then composed and committed `한글` in
a native Wayland text field. On the subsequent R80 reboot the user
IBus service loaded the private component path automatically.

The stock GNOME calendar previously could not start the Evolution
source registry. After installing Ubuntu's Evolution Data Server,
the source registry was active and GNOME CalendarServer responded
over the session bus.

The original R80 Panfrost log included a level-2 MMU translation
fault on a GPU read. R81 includes the [proposed upstream AS interrupt
ordering fix][panfrost-unmask] so a later fault can be delivered after
that address space is re-enabled. The first translation fault's
cause has not been identified.

The R81 handset booted to GDM and accepted touch entry on the screen
keyboard. Its stock Wayland session automatically started the Hangul
engine and composed `한글` again using only touchscreen key events.
Wi-Fi and the GNOME calendar service were active. USB SSH briefly
timed out, and Wi-Fi SSH read the Hangul result from the same boot.
One GNOME Shell `DATA_INVALID_FAULT` occurred during this test.
The next-fault interrupt recovery path was not separately exercised.

[hangul-osk-fix]: https://github.com/libhangul/ibus-hangul/commit/eaaf6aa222926835fa155d587b05c199107cb449
[panfrost-unmask]: https://lore.kernel.org/lkml/20261121-panfrost-mmu-as-mask-v1-1-13ffb84d5562@gmail.com/

### R82 Exynos8895 UFS high-speed timer verification

R81 logged three rejected generic local DME timer writes, at
`0xd041`, `0xd042` and `0xd043`, during the high-speed transition.
The Exynos8895 variant had already programmed its own DL and PA
timers. R82 uses the existing UFS host quirk after the Samsung
high-speed PHY setup succeeds, retaining the values written by the
variant.

The R82 handset booted with its ext4 root on internal UFS and
reported an active two-lane HS-G1 series B link. The three rejected
DME writes were absent. A 32 MiB file was written, synced and
read back with direct I/O, with matching SHA-256 and no reported
UFS transfer or ext4 errors in that interval.

Touch entry in GDM opened the normal GNOME Wayland session. That
session retained the Hangul engine and the legacy OpenGL GTK 4
renderer. GNOME Shell held the DECON KMS and Panfrost render
devices open. UPower exposed the onboard MAX77865 battery.
Ubuntu archive updates succeeded with strict APT error handling
over the Wi-Fi default route.

R82 entered s2idle and resumed on the same boot with an RTC alarm.
Storage returned with the same two-lane HS-G1 series B mode. USB
serial and Wi-Fi reappeared, and the rejected DME writes stayed
absent.

### Mainline Wayland power-key test

The R82 image masked the persistent power-key unit. A transient
service exercised the updated handler against the real mainline
GPIO input interface. Mutter changed the DECON DSI connector
between enabled and disabled in response to display power requests.
An injected long key press opened the visible shutdown confirmation.
Tapping Cancel closed it without a shutdown. An injected short press
requested s2idle, and a prearmed RTC alarm resumed that same boot
after about 20 seconds.

The panel was already enabled after the RTC resume. A second
injected press entered s2idle without an RTC alarm, after which the
Mac no longer saw the SM-G955N USB gadget and pinned Wi-Fi SSH
stopped responding. This left physical button wake and installed
service activation pending. The R83 image was built with the
power-key service mask removed and was not installed during this
test.

### R84 Panfrost MMU host validation

Built the ARM64 6.18 R84 Image, SM-G955N DTB, modules and boot image.
The two Panfrost patches matched the resulting build source. A host
test using the build's MMU enable and page mapping functions checked
interrupt clear and unmask order, preservation of other address
spaces' fault masks, complete mapping, partial allocation failure,
short mapping without an error code, and zero progress in a failing
batch. The rollback cases verified that no installed entries were left
behind and only the mapped range was flushed. Project tests reported
159 cases with 9 skipped and no failures.

R84 was not installed or tested on the phone. The Mac still could not
reach the SM-G955N over USB or Wi-Fi after the R82 s2idle test.
The cause of the earlier runtime GPU fault remains unverified.

### R84 Panfrost, Wayland and power-key qualification

R82 reappeared on USB and Wi-Fi. The journal recorded a same-boot
resume after the earlier interval with no transports. The wake source
was unavailable in this kernel.

Applied R84 after verifying the recovery backups and BOOT readback.
USB serial and Wi-Fi returned. The standard Wayland greeter accepted
the injected touchscreen sequence and screen keyboard. The desktop
opened the Terminal, moved it by touchscreen drag, and showed the
new position in the DECON scanout. GNOME Shell held the DECON and
Panfrost DRM nodes. Strict APT metadata refresh succeeded over the
Wi-Fi default route and the simulated upgrade reported no pending
packages.

The installed power-key unit still used the older GPIO device name.
Installing the tracked unit restored service activation. An injected
short press entered s2idle, the prearmed RTC resumed the same boot,
and USB and Wi-Fi returned. A separate injected press woke the
already-resumed panel. The touchscreen and screen keyboard unlocked
the Wayland session. A long press opened the shutdown dialog, which
was cancelled by touch. These tests did not exercise physical
power-button wake from s2idle.

R84 still recorded a Panfrost DATA_INVALID_FAULT from GNOME Shell
after resume. Bluetooth firmware and Wi-Fi roaming/P2P messages
were also present in the kernel log. No ALSA card or IIO sensor
device was enumerated.

### R85 wake IRQ reporting

Built and applied the ARM64 R85 image with the same Panfrost changes
and PM sleep debugging enabled. The power-key service started from
the installed unit at boot. Wayland screen-keyboard login and USB
serial worked. An injected short press started s2idle. The prearmed
RTC resumed the same boot in about 27 seconds and the system sleep
hook identified IRQ 49 as the RTC alarm. USB serial and Wi-Fi
returned, the explicit display wake command lit the panel and a
strict APT update succeeded via Wi-Fi. The host wake-hook test
matched both power-key labels and ignored volume and RTC labels.
Physical power-button wake still needs a separate test.

### R86 transport recorder and GNOME keyring

The R85 transport recorder exceeded its service runtime limit after
a suspend and ended in failed state. The R86 sampler counts suspend
time against its five-minute window. Host tests checked both the
normal 60-sample limit and a simulated suspend that crosses the
deadline.

On R85 the CS47L93 SPI device was bound to Madera and its codec
platform child was bound, while ALSA still listed no card. The ABOX
read-only diagnostic again found inherited power and clock state.
The BCM4773 diagnostic reached the host request wait with the board
power options enabled and observed no pending data. No IIO device
was present.

R86 booted after verified BOOT readback, exposed USB serial and
rejoined the saved Wi-Fi network. The running recorder matched the
build source hash. Strict APT refresh succeeded over the Wi-Fi
default route, package audit reported no outstanding issues and the
upgrade simulation reported no pending changes. BlueZ started an
eight-second discovery and reported six peers. Pairing and traffic
were outside this run.

The GDM journal showed the PAM keyring module missing even though
the keyring service package was installed. Installed the Ubuntu
libpam-gnome-keyring package. A new touch and screen keyboard login
opened the normal Wayland session. GNOME Shell held the DECON DRM
card and Panfrost render node.

An injected short power key press entered s2idle during the recording
window. The RTC resumed the same boot after about 28 seconds; USB
serial and Wi-Fi returned. The recorder exited successfully about
303 seconds after it started, with no service timeout. The resumed
screen keyboard first appeared after toggling it in Accessibility.
The touch entry unlocked Wayland, and the prior Accessibility
preference was restored. Physical power-button wake was not tested.

The R86 tested login and resume interval contained no Panfrost job
fault, so the new register fields were not exercised by a real
fault. The intermittent GPU fault remains open.

### R87 speaker amplifier and microphone codec

The Samsung 4.4 dream2lte board graph connects the MAX98506 at
I2C address 0x31 to ABOX UAIF4, and CS47L93 AIF1 on SPI to ABOX
UAIF0. R87 adds the MAX98506 codec and limits its first DAI to
48 kHz, stereo, signed 16-bit I2S. The I2C probe reads the
revision without enabling the amplifier. The CS47L93 node also
carries the downstream digital microphone bias references.

The ARM64 kernel, DTB and codec module built. After verified BOOT
readback, the SM-G955N booted R87. The kernel recognized MAX98506
revision 0x80 and CS47L93 silicon revision 1 and bound both codec
drivers. The four bias references were present in the running
device tree. USB serial, Wi-Fi reconnection and GDM remained
available. The project suite ran 162 cases with 9 skipped and
no failures.

There was still no ALSA card or PCM playback or capture device.
The native ABOX CPU DAI, DMA and machine routing are required to
connect these codec endpoints to Ubuntu. No audio signal, sound
pressure or microphone recording was verified by this trial.

### R88 ABOX clock qualification

The Samsung Exynos8895 CAL source identifies the PLL_1061X and the
AUDIF, UAIF0 and UAIF4 divider registers and field widths. The SM-G955N
provider reads these registers after verifying inherited ABOX power.
It is read-only and leaves rate changes and gates untouched. A host
test used the driver calculation with both signs of the fractional
PLL multiplier and verified the divider and unpowered cases.

Built the ARM64 R88 kernel, DTB and module. After BOOT readback
verification, the SM-G955N booted and the opt-in clock provider
registered. It reported the PLL at 1179648040 Hz, AUDIF at
49152001 Hz, and both UAIF divider outputs at 24576000 Hz.
These are decoded register rates, not measurements of the serial
pins. At this AUDIF rate a divider of 32 corresponds to the
1536000 Hz clock for the initial 48 kHz stereo, 16-bit I2S stream.
The divider was not changed in this trial.

The MAX98506 and CS47L93 still bound to their drivers. ALSA still
listed no card, so speaker playback and microphone capture cannot
be started on this kernel. Native ABOX PCM/DMA and clock/serializer
configuration remain necessary. The project suite ran 162 cases
with 9 skipped and no failures.

### R89 speaker and microphone serializer clock rates

The 4.4 ALSA reference had advanced RDMA0 for the speaker and
WDMA1 for the primary microphone. Its capture route used UAIF0,
NSRC0, SPUM ASRC1 and SIFM0. R89 only changes the serializer
divider operation on the 6.18 path.

On R89 the opt-in trial identified the Exynos8895 ABOX and verified
both UAIF0 and UAIF4 divider outputs at 1536000 Hz, the bit-clock
rate for stereo S16_LE at 48000 Hz. The provider restored both
to their inherited 24576000 Hz rates. This was clock register
readback while the serializers were idle. No pins or audio signal
were measured. The MAX98506 and CS47L93 bound, and USB serial
and Wi-Fi remained available.

The host test exercised the exact divider operations, including
the 32:1 divider, original-value restoration, refusal while the
DSP or serializer is active, and a simulated failed write. The
project suite ran 162 cases with 9 skipped and no failures.

ALSA still listed no card and there was no playback or capture
PCM to exercise. R89 has no native ABOX PCM/DMA binding or ASoC
machine routing.

### R90 ABOX address translation and muted DMA trial

The real ABOX client joined an Exynos System MMU DMA domain. A
32-bit allocation could reach an exclusive end outside the DMA
register range. With a 31-bit allocation limit, all pages of an
allocated 64 KiB trial buffer matched the translated addresses.
No audio registers were changed by the mapping check.

A separate bounded RDMA0 trial with zero samples and no amplifier
writes reached the running state but the hardware pointer stayed
at zero. Applied the SPUS bank fields found in the SM-G955N
Calliope firmware and repeated the test. The pointer changed in
all 25 sampled intervals. The trial stopped the engine and restored
the audio registers.

### R91 native playback qualification

After BOOT verification the SM-G955N booted R91 and the native
ASoC card exposed the Internal Speaker playback PCM. A one-second
48 kHz S16 stereo tone completed through ALSA with 44 distinct
hardware pointer samples. WirePlumber exposed Built-in Audio Stereo
as its default sink. The same tone completed through PipeWire with
48 distinct hardware pointer samples. Physical audibility was not
measured. The ASoC log included a warning about shortening the
card driver name. ALSA and PipeWire exposed no capture source.

Installed and enabled the model-specific speaker service. A normal
reboot changed the boot ID, the service started automatically and
ALSA enumerated the same hardware playback PCM. The project suite
ran 162 tests with 9 skipped and no failures.

### R91 microphone transport and Firefox

A diagnostic reused the speaker device's translated DMA domain
with playback idle. The first UAIF0-to-WDMA1 trial did not advance
and reported a microphone FIFO overrun. The handset's Calliope
firmware identifies the NSRC0 bank at ABOX offset 0x0328. Using
that bank, the WDMA1 pointer changed in all 25 sampled intervals
and no overrun was reported in the final UAIF0 status. Both trials
stopped the DMA and restored the touched registers. The microphone
codec was not wired into the trial, so it proves DMA transport
only. ALSA still reported no hardware capture device.

Installed Firefox 160.0.1 for ARM64 from Mozilla's signed
APT repository. Checked the repository signing-key fingerprint,
the installed desktop launcher and a 320 x 240 headless render.

### R92–R96 native audio and Firefox playback

R92 enumerated the speaker and microphone in ALSA. It recorded
96,000 frames in two seconds with essentially no input signal.
R93 loaded the codec's MICVDD regulator and exercised independent
playback and capture concurrently. A four-second ALSA capture
returned 192,000 frames. Both hardware pointers advanced during
playback, and a separate codec tone produced a full-scale waveform
in the capture buffer. The codec tone test confirms the digital
path through AIF1 and WDMA1. The built-in microphone's acoustic
response did not match the speaker's reference tones in R93.

The R94 capture readback showed that MICBIAS1 still bypassed the
regulator after the 1.8 V level was programmed. R95 clears bypass
and sets soft start to match Samsung's dream2lte board setup.
During the R95 test both hardware pointers advanced at the same
time. PipeWire captured 466,944 frames. The reference tones did
not yield consistent acoustic correlation. The native ALSA UCM configuration selected HiFi, Internal Speaker
and Internal Microphone. WirePlumber attached the hardware playback
and capture devices as the default sink and source.

Firefox's earlier user journal contained repeated Panfrost buffer
allocation failures with errno 12. R93 reproduced three Panfrost
GPU job faults during the same 720p YouTube video's load. At the
13.1-second content sample, 219 of 392 frames were dropped and
available memory was about 118 MiB. R94 added the Samsung upper
memory bank. Linux reported 3,942,344 KiB total and retained its
low-address CMA areas. The same video played for 26.1 seconds
through the ALSA sink and dropped 6 of 785 content frames. The
first 13.9 seconds dropped 3 of 417 frames. This test interval
logged no Panfrost job fault or buffer allocation failure. It
used the packaged Firefox on GNOME Wayland with no software
rendering override. These are bounded tests and do not establish
that the intermittent GPU fault is eliminated.

R95 repeated 25.6 seconds of the same content at 720p and
dropped 22 of 768 frames. Firefox and GNOME Shell both held the
Panfrost render node, verified through DRM file descriptors.
No Panfrost job fault or buffer allocation failure was recorded
during this second test interval.

R96 booted after BOOT readback verification and automatic recovery
return. The regulator framework changed MICVDD from 2.5 V to 3 V
and reported it enabled during capture. The PipeWire duplex trial
returned 464,896 frames and 62 progress samples with both hardware
pointers advancing. The reference tones were not recovered from
the microphone, so physical speaker audibility and intelligible
acoustic capture remain unverified. The project suite ran 162
tests with 9 skipped and no failures.

R96 repeated 25.9 seconds of the 720p content with 8 drops in
779 frames and an advancing speaker PCM pointer. Firefox and
GNOME Shell both used the Panfrost DRM render node. No buffer
allocation failure was observed. The kernel did report one
DATA_INVALID_FAULT from a Firefox Renderer job, so this is a
playback improvement with an open GPU driver issue.

### R97 Ubuntu hardware integration

The SM-G955N booted R97 after automatic recovery and BOOT verification.
The CS47L93 mono mux warning and the BCM4361 roaming and P2P boot errors
were absent. NetworkManager connected on its saved 5 GHz profile.
A strict APT refresh over the Wi-Fi route reached the Ubuntu and Mozilla
repositories. The package audit was clean and the upgrade simulation found
no pending upgrades. There was one channel query error during teardown for
suspend. NetworkManager reconnected after wake.

The Semco E32 Bluetooth patchram from the device's Android SYSTEM
partition replaced ROM build 0000 with build 0405 during a reversible
serdev trial. BlueZ reported the controller powered, and the firmware was
then provisioned from the read-only SYSTEM partition. A normal reboot
loaded build 0405 again. After the suspend test, an eight-second BlueZ
scan recorded twelve devices. Pairing was outside this run.

GeoClue returned one city-level location update using the existing Ubuntu
location settings. The native BCM4773 path exposed no IIO devices or live
GNSS fix, and ModemManager reported no modem. The display still has no
native backlight class device. UPower reported the installed battery and
the Ubuntu audio session exposed the internal speaker and microphone.

An immediate post-login power-key attempt on the previous daemon did not
receive a screen-lock confirmation. The same daemon worked once GNOME
finished startup and the handset resumed from 28 seconds of RTC-timed
s2idle on the same boot. The new daemon repeats a lost logind lock request
and still requires a confirmed lock before suspend. The updated daemon entered s2idle immediately after login once the lock
was confirmed. The RTC resumed the same boot after 25.5 seconds and both
USB serial and Wi-Fi returned. The kernel's error-priority journal had no
entries at that point.

The screen remained blank after RTC wake. A later injected short power
press was followed by loss of USB and Wi-Fi, so the journal for that
press could not be read. The updated guard treats a short press on the
locked Wayland session with a pending resume marker as display wake.
This guard passed the host regression test and still needs deployment
and handset verification. The full host suite ran 164 tests with 9
skipped and no failures.

### R98 display and sensor transport

Built the ARM64 Linux 6.18 R98 kernel, SM-G955N DTB, modules and BOOT
image. The DECON change preserves the existing framebuffer lifetime
and zero-copy scanout. It reads the shadow address only while the
display power domain is on. The R97 screen-wake incident did not
yield a register capture, so a stale DECON address remains a candidate
to test on the handset.

The diagnostic follows Samsung's two-transfer SSI receive sequence,
with a 254-byte data limit and a nonzero payload length required
after the second transfer. It still requires an asserted HOST_REQ.
The earlier BCM4773 trial did not observe HOST_REQ, and R98 does not
expose IIO devices or a GNSS source.

USB serial, USB Ethernet, recovery ADB and the pinned Wi-Fi route were
unavailable. R98 and the pending Power Key wake guard were not deployed.
The host suite ran 164 tests with 9 skipped and no failures.

### Linux 6.18 Ubuntu userspace profile

The offline stage tests passed for stock WirePlumber, network-based
GeoClue, the native audio and power-key services, and the opt-in
manual suspend conditions. A downstream WirePlumber mask is rejected
by the native profile. Tests also checked that a mismatched module
release is rejected before install and that a matching release can be
staged again without copying build-tree symlinks.

The SM-G955N remained unavailable over USB and Wi-Fi in this run.
No image or service changes were applied to the handset.

The Ubuntu 24.04 ARM64 image built successfully with the exact R98
module release. The ext4 check and offline profile validation passed.
The image's module dependency index lists Broadcom Wi-Fi, DECON,
and the native ABOX modules. The R98 kernel builds Panfrost in.
The host suite ran 167 tests with 9 skipped and no failures. The
image and its validation receipt are private build artifacts.

### R98 boot on the existing Ubuntu filesystem

After USB and Wi-Fi returned, the handset was confirmed to be running R97.
The R98 modules were staged over authenticated SSH. The handset returned
to TWRP automatically, and fresh recovery backups were verified before
the BOOT-only installation. The BOOT image passed readback verification.
The existing Ubuntu filesystem was kept in place.

R98 reached the running system state with GDM and NetworkManager active.
USB Ethernet SSH and the dedicated USB serial device returned. Wi-Fi
reconnected automatically. With traffic routed over Wi-Fi, Ubuntu fetched
19.3 MB during apt update and completed an apt upgrade simulation. GDM
started GNOME Shell on Wayland, enabled atomic modesetting on DECON, and
opened the Panfrost render node. The error-priority kernel journal contained
no entries during this bounded run.

The PipeWire duplex test completed playback and captured 462,848 frames,
with 62 samples where both ALSA hardware pointers progressed. The captured
signal did not show a repeatable match to the playback tones. Physical
speaker audibility and intelligible microphone pickup remain outstanding.

The installed power-key script matched the reviewed wake-guard source,
its unit started successfully, and all 11 host regression tests passed.
This run stopped at the GDM greeter. Touch login, desktop scanout buffer
identity, suspend display wake and rotation were not exercised. No IIO
sensor devices were exposed.

### R99–R100 speaker and microphone signal tests

Compared the port with the pinned Samsung dream2lte DTS, MAX98506
driver, Madera driver, and handset mixer routes. R99 and R100 were
BOOT-only updates from verified TWRP backups and both booted the
existing Ubuntu filesystem. The ARM64 kernel and exact-release audio
modules built successfully for both revisions. The host suite ran
167 tests with 9 skips and no failures.

ALSA playback and capture ran simultaneously on the handset. R100
confirmed that the amplifier's global output enable and speaker/boost
enable were asserted during playback. The clock-mode register still
read 0x40 while running after moving the MDLL update to trigger time.
The gain field changed from 1 to 7, and microphone input control
changed from 0x8c00 to 0x8800. The error-priority kernel journal had
no entries during the R100 test.

The CS47L93 internal tone produced stable PCM on both channels through
AIF1 and WDMA1. The on-device speaker tone and the separate host
speaker pattern did not produce a repeatable corresponding signal in
recordings from the physical microphone. Testing the alternate IN3
channel and a high-pass path did not resolve this. These results
qualify the tested digital paths and leave speaker audibility and
the microphone's acoustic response open.

PipeWire and WirePlumber exposed the internal speaker and microphone as
the R100 desktop defaults. The duplex test captured 461,824 frames
and saw both PCM hardware pointers advance in 62 samples.

### R100 owner-assisted acoustic test

After the owner restarted the handset, the pinned USB serial and USB SSH
paths returned. Two direct ALSA playback runs completed with three
ascending-pitch markers per run. The owner
reported hearing none. An independent 18-second direct ALSA capture
returned 864,000 frames per channel while the owner clapped three times
near the bottom microphone port. The 100 ms RMS baseline was 4,185 and
the maximum after the baseline window was 4,304. The capture showed no
three distinct clap transients. Only summary measurements were kept.

A read-only inspection of the handset's Samsung SYSTEM mixer confirmed
the speaker's DSM-enabled UAIF4 route via SPUS OUT7 and SIFS1. R100 uses
the direct RDMA0 and SPUS OUT0 path. The factory primary microphone route
uses IN3L through LHPF1 and ASRC1IN1L before AIF1 TX; R100 routes IN3L
directly. These differences identify comparison targets. They do not
establish which part of either path causes the acoustic failure.

### R101–R104 factory audio path trials

R101 tried changing the CS47L93 AIF1 clock domain at hw_params. The
codec rejected the change with EBUSY because its DAI was already
active. R103 selected the domain at link initialization and captured
45 seconds at 48 kHz. A readback showed the desktop audio policy had
reapplied the direct IN3L mux during the first run.

The isolated R103 run paused and restored WirePlumber. A register
snapshot during recording confirmed ASYNCCLK enabled, AIF1 TX1
selecting ASRC1IN1L (0x90), the ASRC mixer selecting LHPF1 (0x60),
and ASRC1 lane power enabled (0x2). The owner clapped three times
near the primary microphone. Each channel recorded 2,160,000 frames.
The baseline 100 ms RMS was 1,301 and the largest subsequent window
was 1,444. There were no three distinct clap transients.

R104 independently fed RDMA7 through SPUS OUT7, SIFS1, and UAIF4.
Four repeated tone groups completed, with 10 distinct playback
hardware-pointer samples per group. The owner reported hearing none.
The kernel error-priority journal had no entries during the R104
trial. The CA7 run bit was clear in the boot snapshot. Full Samsung
DSM still requires the Calliope boot/ready handshake, the audio
IOMMU firmware mapping, and ERAP transport and parameter setup.
The OUT7 experiment covers only the downstream hardware selector.

R101, R103 and R104 booted after protected-partition backup and BOOT
readback checks. R102 was built and skipped because its microphone
clock setup still used the failed R101 sequence. The host suite ran
167 tests with 9 skipped and no failures.

Restored the byte-identical R100 BOOT image with readback verification.
USB serial confirmed R100 with GDM and the native audio unit active and
both ALSA PCMs registered. The two route patches remain proposals.

### R100 Calliope bootstrap and microphone PDM comparison

The handset's read-only SYSTEM supplied three Calliope images and six
DSM and other audio images. The extended provisioning script compared
all nine installed copies against their source. The ARM64 module built
against the R100 kernel release. The stage verified the DRAM and IVA
translations for 3,200 pages in the active Exynos audio IOMMU and then
released those mappings.

The first opt-in attempt started CA7 and timed out without observing
BOOT_DONE. Its shutdown did not confirm CA7 off, so the module retained
its backing memory and the handset was rebooted. The revised attempt
asserted the stock ABOX DRAM request before CA7 start and explicitly
powered CA7 off before restoring SRAM and the saved control registers.
The firmware reported a prefetch abort over SRAM system IPC with fault
status 0x05 and address 0x910223e0. The same fault occurred with the
stock CHIPID window mapped read-only. The handset firmware's first-level
MMU table was examined at the fault: its 0x910 entry was zero, while the
0x800 and 0x900 entries were populated. This is a Calliope-side boot
failure before the ready handshake. The outbound RESUME request and DSM
playback could not be exercised.

An independent ALSA test selected IN3L and IN3R separately, temporarily
paused WirePlumber, and verified the active muxes. An owner-assisted
65-second recording captured 3,120,000 frames per channel. The 100 ms
RMS baselines were 4,182 and 4,183; the maximum afterward was 4,291 for
both. Three distinct clap transients were absent from both channels.
No recordings were retained. The native mixer configuration and user
service were restored.

R100 and the native PCMs remained available afterward. No BOOT update
was applied in this run. The host suite ran 167 tests with 9 skipped
and no failures.

### Calliope DRAM readback with the audio IOMMU powered

The staged SRAM and DRAM image checksums matched the firmware copies
examined offline. The Samsung reset code and live ABOX remap values
agreed. With the vendor AUDIF divider (47, about 24.576 MHz), the
original prefetch fault repeated at the same address and the divider
was restored.

The 6.18 native playback client and its Exynos audio IOMMU supplier
were both runtime-suspended at idle. With the original loader, an
SRAM-resident CA7 data probe read three zero words from the staged
DRAM image. Adding the native client's runtime PM reference changed
the CA7 readback to 46316860, f8b0f002, 21086860, which exactly matched
the image at offset 0x1d4. The probe used temporary SRAM and the same
fixed mappings as the firmware trial, then powered off and restored
the SRAM state.

The stock firmware trial with the IOMMU active stopped answering USB,
Wi-Fi and serial. A normal restart recovered the handset on R100.
A second trial disabled the outbound RESUME call entirely. The
transports still disappeared and the owner subsequently confirmed
that touch had stopped responding. The next boot recovered a pstore
record with a write at 0xa0570000, inside the vendor VSS window at
0xa0000000–0xa05fffff. The stage now provides private backing for that
range. A staging-only trial checked and released all 4,736 mappings.
With the VSS window present, a receive-only trial reached IPC 1:0xc0,
which the Samsung ABI identifies as ABOX_REPORT_COMPONENT. The
diagnostic stopped the core, restored its hardware state, and returned
with USB still responsive. BOOT_DONE, DSM output and microphone capture
remain open.

### Optional GDM startup login

On R100, the GDM service read the mainline initramfs-generated
configuration under /run. Installed the opt-in service drop-in at
/etc/systemd/system/gdm.service.d/90-g955n-autologin.conf. After an
actual reboot, logind reported an active seat session for ubuntu with
Service=gdm-autologin and Type=wayland, and GNOME Shell was running.
The drop-in edits GDM's login configuration only.

### R100 Calliope ready handshake and DSM read

The module was built against the R100 release and tested on SM-G955N.
It acknowledged validated OEM and ERAP component reports and received
BOOT_DONE version 0x43534130. A separate attempt confirmed the
firmware consumed the system RESUME message.

The DSM read first encountered the asynchronous boot gear request
(id 0xb00d, gear 3). The Samsung clock table gives gear 3 one third of
the 48 kHz audio PLL, with no additional INT QoS floor. The diagnostic
verified the existing PLL rate and divider and sent CHANGED_GEAR with
the measured CA7 clock rate. Two trials returned 146 DSM parameter
words. The final run returned the DSM enable flag as 1.

The module powered off CA7, restored SRAM and control registers, and
released 4,736 mapped pages. R100 remained accessible over USB with
Wayland, WirePlumber and both native ALSA devices present. The test
started no playback or recording and made no calibration writes.

### R100 silent firmware PCM and independent microphone reference

The Samsung SYSTEM mixer selects ERAP DSM On, NSRC3 from UAIF4, SPUS
OUT7 to SIFS1, and SIFS1 to UAIF4 for the media speaker. On the SM-G955N,
the diagnostic resolved the DSM control from its live component
descriptor, set it to 1, and read back 1. The firmware consumed the PCM
OPEN, SET_BUFFER, HW_PARAMS, PREPARE and TRIGGER messages and programmed
RDMA0 for the mapped 16 KiB zero-filled ring at 0x81000000.

With the UAIF4 clock and selectors in place, two trials showed RDMA0
hardware position movement. Neither observed a firmware PCM pointer
notification during the 160 ms trial. STOP, HW_FREE and CLOSE were
consumed, DSM On read back as 0, and the module restored its SRAM,
clocks, selectors and DMA registers. The final trial released all 4,740
mappings and USB remained responsive. The amplifier was not enabled.

The R100 microphone PCM returned 527,712 stereo frames while the Mac
sent 940, 1380 and 1770 Hz in sequence to its built-in output. Neither
recorded channel reproduced the expected timed sequence. The host
output selection was verified in software; acoustic level at the
handset was not independently measured. No recording was retained.

The stock PCM lifecycle is exercised by the one-shot module. A
desktop ALSA stream connected through firmware, the amplifier's
current/voltage feedback, audible output and acoustic capture remain
unqualified.

### R100 microphone acoustic reference and muted MAX98506 feedback

The Mac's normal output was NanoKVM-Pro. The built-in speakers were
muted with their saved level at 64%. Temporarily selected the built-in
speakers, cleared mute, and set the output to 88%. Restored both the
built-in volume/mute settings and the original default output after
each run.

At 48 kHz, each native ALSA microphone recording returned 527,712 stereo
frames. The Mac emitted 940, 1380 and 1770 Hz separated by silence. The
first capture peaked at 3.50, 5.75 and 7.75 seconds for those frequencies
and the repeat peaked at 3.75, 5.75 and 8.00 seconds. On the repeat, the
three spectral amplitudes rose from baselines 61, 97 and 48 to 257, 305
and 154. Both PCM channels carried the same mono signal. This qualifies
acoustic input through the existing R100 microphone PCM. It does not
qualify independent stereo microphones. No recordings were retained.

The muted PCM test used the live MAX98506's parent codec phandle and
read back the stock current and voltage monitor slots and output
high-impedance mask. The VMON and IMON ADC enable bits were set and
UAIF4 receive was enabled. Firmware still started RDMA0 and the hardware
position advanced. After the trial the driver restored monitor registers
and verified the amplifier remained disabled. This checks the feedback
configuration; amplifier feedback with a driven speaker, a persistent
ALSA-to-DSM stream, and audible speaker output remain open.

### R100 experimental ALSA-to-DSM playback

The one-boot module was built against the R100 kernel and selected by
the native speaker service, with automatic fallback to the installed
module on later boots. Normal ALSA aplay opened the existing Internal
Speaker PCM. Calliope configured RDMA0 for the actual ALSA ring, accepted
PCM start, and advanced the hardware position. Its asynchronous log and
dump registrations were identified during real streams. The driver
bounds-checks the firmware diagnostic buffers, acknowledges the reports,
and retains no diagnostic audio.

Playback still underruns or fails with EIO. In one active sequence the
RDMA position moved by roughly one 4 KiB period per 4 ms, with larger
steps in some samples. A 48 kHz S16 stereo PCM nominally transfers
192,000 bytes per second. Restoring the stock 48 kHz configuration and
setting the SPUS sample banks did not complete the acoustic playback
test. A simultaneous microphone test captured up to 19,456 frames before
playback ended early. No complete reference sequence or normal amplifier
feedback with an audible speaker was verified.

The test module stopped firmware and DMA, restored amplifier settings,
and released the mappings. The experimental deployment was removed.

Installed GNOME Disks, GNOME Logs, HardInfo, lshw, v4l-utils, evtest,
libdrm-tests and lm-sensors via the Ubuntu 24.04 package repositories.
All eight requested packages and their commands were present. APT
reported zero upgrades and zero removals.

### R100 DSM underrun isolation and acoustic comparison

A read-only comparison used the same 48 kHz stereo ring on the R100
native path and the opt-in DSM driver. Buffer geometry matched. The
native path advanced one 4 KiB period in about 21 ms, while the
unclocked DSM mix path advanced by a period in about 4 ms in many
samples. Enabling the stock UAIF0 transmit clock and SIFS0 selection,
alongside the UAIF4 output, restored the native position cadence.
A remaining short stream failed at a Calliope REPORT_DUMP notification.
The driver now acknowledges unused dump messages without touching their
buffers.

On the SM-G955N, two seven-second aplay streams completed without an
underrun. Each simultaneous microphone recording returned 337,920
frames. Raising the stimulus level did not produce the three expected
tones in order. While active, MAX98506 readback showed global output,
speaker and boost enabled as well as VMON and IMON configured. A separate
read-only ERAP telemetry trial returned zero for all six DSM speaker
power queries through the silence and tone windows. RDMA7 was idle on
the normal trial. A comparison using PCM channel 7 did not start its
DMA; toggling UAIF4 mode did not recover the acoustic sequence either.
An optional VI Sensing control request produced a system-clock request
outside the diagnostic's supported handling. Those comparison changes
were excluded from the driver. No audio recordings were retained.

This qualifies ALSA DMA timing and teardown on the tested DSM path.
Acoustic speaker output and live amplifier feedback are still open.
The device was restored to the previously installed audio module
after the one-boot experiments.

### R100 physical loudspeaker isolation

A seven-second, 48 kHz stereo ALSA reference stream containing 900, 1300
and 1780 Hz tone windows completed without a reported underrun. The phone
captured 337,920 frames through its microphone. None of the runs showed
the expected time-ordered tones in the recording, so acoustic playback
remains failed.

During the native R100 run the RDMA playback ring contained 8,090
nonzero samples out of 8,192, with a peak magnitude of 7,200. The speaker
interface clock pins changed state, while the speaker data pin did not.
With Calliope DSM and the paced SIFS0 route, the same nonzero PCM reached
the ring and a sample of 8,192 reads recorded 3,378 transitions at the
SoC speaker data pad. The pad reads establish activity. Their sampling
rate is insufficient to decode the I2S frames or establish signal
integrity at the amplifier.

In an active DSM run, the MAX98506 block and global enables read back
as 0x93 and 0x80. DSM reported zero speaker power in six active-playback
queries with the paced route. Applying the factory amplifier input
routing and ALC settings, and separately enabling the factory ASRC
settings, produced no acoustic pass. Neither trial is enabled by
default. Writes of the MDLL multiplier read back as zero in the
multiplier field for both clock sources with the amplifier disabled.
That observation does not isolate an amplifier clock fault.

A passing playback test requires the three expected tones in order in
the acoustic recording. ALSA completion, pad activity and readable
enable bits are intermediate checks. The remaining fault is between the
observed SoC output activity and acoustic output, with valid I2S framing
at the amplifier and the speaker output stage still unverified.

### R100 speaker clock, factory calibration and VI comparison

A timestamped read-only sample of the SoC audio pads showed coherence at
the expected 48 kHz frame clock and 1.536 MHz bit clock. It does not
establish signal integrity or framing at the MAX98506 pins. A one-boot
comparison reversed the amplifier's sample edge and enabled its clock
monitor. Both settings read back while the amplifier was enabled. Status
registers 0x02 through 0x07 read zero, and no time-ordered acoustic
reference was detected.

The real handset's resistance and temperature calibration files were
present under read-only EFS. A volatile Calliope trial used Samsung's
RDC-only write command and matched both fields through a subsequent
firmware read. EFS remained read-only. Neither that trial nor a trial
with VI Sensing enabled as well recovered the acoustic reference. Each
explicit seven-second playback returned zero and the parallel microphone
captured 337,920 frames. No recordings were retained.

VI Sensing requested a 286 MHz minimum memory-interface clock. The
diagnostic observed the IPC without changing the clock. No MIF devfreq
device was exposed by this R100 image. The request caused the earlier
experiment to abort, but accepting the transport notification allowed
an explicit stream to run to completion. Stream setup and teardown
still received unhandled asynchronous messages in other opens. The VI
result does not qualify actual current/voltage feedback or show that
the requested memory clock was met. The comparison modules were
withdrawn. Acoustic loudspeaker output remains unresolved.

### R100 speaker serial data and MIF clock readout

Timestamped, phase-folded SoC pad samples established what the DSM
trial actually sent. In the silence window the two speaker data slots
decoded to zero while the frame and bit clocks were running. During the
reference pattern, the data one bit after the I2S frame edge decoded to
the supplied 16-bit stereo pairs 0xfca9/0x014a and 0x0357/0xfeb6.
This confirms those PCM words at the SoC speaker pad. It does not verify
electrical levels at the amplifier pins or any analog speaker output.

A standalone native playback stream completed with the speaker pad
clocks and data low in the sampled windows. With simultaneous capture,
the native speaker clock pins were active while the data stayed low,
despite 8,088 of 8,192 samples in the playback ring being nonzero.
Selecting the native SIFS0 mixer route caused a PCM I/O error. Selecting
the internal UAIF4 parent and manually enabling its reset clock left
native output silent. Neither change was retained.

All four MIF PLLs read as enabled and locked at a computed 3.588 GHz
with the DDRPHY mux selecting the PLL. The pre-divider register held
0x3 in both idle and active DSM playback snapshots. These are direct
clock-tree observations. They do not establish whether the firmware
satisfied the ABOX memory bandwidth request as an operating-point vote.
The live DVFS mailbox layout failed the queue transport preflight, so no
mailbox command was sent.

Writing the stock MAX98506 MDLL multiplier with the amplifier enabled
still read back 0x40 rather than 0x46. The original state was verified
after the probe. A seven-second application stream finished while the
microphone captured 337,920 frames, with no time-ordered acoustic tone
sequence. Clock, framing and test sample words are accounted for up to
the SoC pads. The amplifier input levels, boost supply and analog output
with the speaker load remain unverified. R100 stayed installed.

### R100 amplifier receive and supply-sense checks

With the stock DSM calibration and VI Sensing requested, six reads of
the documented power parameter (136) returned zero. The MAX98506 global
enable and speaker/boost/VI enables read back as 0x80 and 0x93. Five
read-only snapshots found no nonzero amp live, state or flag bits in
registers 0x02 through 0x0a. The ABOX UAIF4 status register at 0x54c
reported 0x2 (receive-side error) throughout the normal comparison.

In a one-boot diagnostic, temporarily routed UAIF4 receive via NSRC0 to
the same WDMA1 path used by the main microphone. The playback finished
without a reported underrun, WDMA replaced the initialized 0x5a5a test
pattern, and all 337,920 received stereo frames were zero. The six
UAIF4 status reads were zero while WDMA1 drained the input. The result
isolates the receive-side error from the zero data. It does not
establish whether valid feedback is present at the amplifier pins.

The MAX98506 revision 0x80 acknowledged I2C writes to the stock-header
supply monitor registers 0x24 and 0x25, but read both back as zero with
the supply ADC bits enabled. The result was the same with the
amplifier disabled and during an enabled silent PCM stream. The
diagnostic restored the original ADC settings. A boot trial that
required the programmed monitor settings rejected them before output
started. No valid VBAT or VBST reading from the amplifier was obtained.
The separate MAX77865 fuel gauge reported the battery present at about
4.35 V. That reading does not measure the amplifier boost rail.

Physical measurements at the amplifier I2S input, its boost supply and
the speaker contacts remain open. The available remote readings do
not distinguish an electrical-path fault from an amplifier or
loudspeaker fault. No boot or vendor partitions were written. The
temporary input routing and supply-monitor comparisons were removed.

### R100 speaker load differential

During two verified silent DSM streams, alternated the MAX98506
global enable on and off three times each and read the whole-device
MAX77865 battery current. All six amp states read back as requested in
each run. The measured difference changed direction across repeats.
USB stayed attached, and the gauge measures net battery current across
the whole handset. It cannot establish whether the amplifier's local
boost converter or speaker output is working. The original global
enable was restored during each stream and the amplifier disabled as
normal at teardown. The trial audio service was then removed.

The SoC output and WDMA evidence leave three checks requiring a local
electrical comparison: I2S at MAX98506 DIN, the amplifier's local
boost/analog supply, and differential PWM at the speaker contacts.
The earlier #58 acoustic pass was on this handset but predates these
measurements. R100 remains installed.

### R100 Android speaker HAL parity check

Read the matching Android audio HAL from the handset's SYSTEM partition
with a read-only, no-journal-replay mount. The HAL's speaker route calls
`do_open_spkamp_stream`, which opens and starts board PCM devices 7,
11, 12 and 6 in that order and attempts a 1024-byte zero write. These
devices map to RDMA7, WDMA3, WDMA4 and RDMA6. The two playback PCMs use
48 kHz, stereo S16, 192 frames per period and two periods. The capture
PCMs use stereo S16 at the same rate with 960 frames per period and four
periods. Samsung's WDMA3 trigger also submits a real-time IPC request.

An isolated R100 comparison allocated a separate private coherent DMA
region for each stock alias. WDMA4 started after the test configured
all four streams before triggering them and sent the WDMA3 real-time
request after the triggers. WDMA3 and RDMA6 also entered their enabled
states. RDMA7 stayed idle. The ordered seven-second ALSA playback
completed and the microphone returned 337,920 frames without reproducing
the ordered reference tones. Some firmware exchanges still ended in
`-EPROTO` on asynchronous system messages. Accepting a memory-interface
clock message for transport did not apply a memory clock floor.

The entire host WDMA4 buffer at `0x82400000` retained its initial
`0x5a5a` pattern over six observations. A second register snapshot,
with the stock SPUM ASRC and SIFM3 selections applied, identified the
actual WDMA4 hardware buffer as `0x80888000..0x80888780` in the
firmware DRAM window. Its configured period was `0x3c0` bytes. The
untouched host alias is therefore insufficient evidence for or against
amplifier feedback. The second trial's parallel capture returned EIO
and did not provide another acoustic measurement.

A read-only diagnostic sampled all 960 words in the firmware-selected
ring six times at one-second intervals. Every sample was zero in all
six windows while RDMA0 was advancing. Since the ring was read without
writing a test pattern into firmware memory, this cannot distinguish
no write from a write of zeros. The parallel microphone read again
returned EIO. No acoustic recovery was demonstrated by the stock HAL
sequence. The same handset had passed a loopback test on kernel #58
without userspace opening the stock auxiliary nodes. The Android HAL
difference is real, but is insufficient to attribute the silence to
that sequence alone. The firmware PCM tests were one-boot modules.
R100 remains the installed kernel and the normal service is restored.

### R100 kernel58 speaker route and external acoustic control

Kept the R100 kernel and used temporary modules to compare against the
kernel58 UCM path. Selected SPUS OUT0 into SIFS1 and set ASRC0 On,
leaving the R100 SIFS0 clock pacing in place. Confirmed the selectors
while streaming. Both the original amplifier setting and a comparison
with the factory input slots, ALC and boost-limiter registers and the
kernel58 low gain were tried. The amplifier read back slot register
`0xc0`, gain register `0x01`, block enable `0x93` and global
enable `0x80` during the latter run.

A separate test dropped the global enable for 50 ms after PCM had
started, then restored and read it back while the power blocks were
still enabled. In all three comparisons ALSA playback finished and
the microphone captured 337,920 stereo frames. None reproduced the
ordered acoustic reference. The additional 20-segment frequency
pattern on the factory-settings trial matched 7 of 20 segments after
a latency search. Shuffling the segment order produced an empirical
p-value of 0.56. A digital reference sanity check matched 20 of 20.

After removing the comparison modules and rebooting R100, both ALSA
devices and the normal audio services were present. The first coded
external control was inconclusive. An independent ordered reference
from the Mac's built-in speaker then produced three clear peaks at
940, 1380 and 1770 Hz from both ALSA capture channels in a 527,712-frame
recording. This confirms acoustic input at the present setup and
does not establish handset loudspeaker output. The Mac output device,
volume and mute were restored and no raw recording was retained.
The handset trials still leave the amplifier input, boost rail and
speaker contacts unverified.

### R100 comparison with the kernel58 AUDIF clock

The archived kernel58 warm-reboot test detected the two sequenced
stimulus frequencies in the built-in microphone capture. The archived
result explicitly leaves human audibility unconfirmed.

Samsung's UAIF hardware-parameters callback requests 6.144 MHz for
AUDIF from a 48 kHz, stereo, 16-bit stream. Its clock arbitration
selects the highest outstanding DAI request. R100 reported 49.152 MHz
at boot. A one-boot comparison applied divider 192 in place of 24
and verified that UAIF0 and UAIF4 still reported a 1.536 MHz bit
clock. The test restored divider 24 after each stream.

The lower AUDIF rate produced ALSA EIO in the duplex test. A separate
playback-only test returned EIO with the microphone PCM closed.
An intervening firmware log registration (system message 0x10,
ring ID zero at 0x80b00000) also exposed a distinct mailbox failure.
A temporary variant acknowledged the diagnostic reports and completed the
DSM-off exchange. Playback still returned EIO at the lower clock.
The lower clock setting is therefore experimental and was withdrawn.

The tracked Calliope module now consumes optional diagnostic
notifications while waiting for the DSM component response. During
playback it advances the log reader only for an initialized ring
bounded by private firmware DRAM. A separate build of this change at
the original R100 clock completed a seven-second ALSA stream,
captured 337,920 microphone frames, and shut down the DSP without
the observed protocol error. The recording did not reproduce the
ordered speaker tones. The test module is opt-in.

### R100 amplifier decoder and physical clock checks

On an otherwise silent 48 kHz Calliope playback, raw SMBus reads
from the MAX98506 matched the normal regmap clock readback of
`0x40`. Samsung's 4.4 driver treats this register as cacheable and
seeds the clock multiplier to `0x06`, so its software register
image alone cannot establish that the working boot read back
`0x46` from the chip.

With the speaker and boost blocks temporarily disabled, the
decoder comparison enabled the clock monitor and applied normal
and out-of-frame input slot settings. Raw reads verified both
settings and restoration. Live, state and flag registers
`0x04`, `0x07` and `0x0a` stayed zero in both cases. This
did not establish whether the amplifier decoded the supplied
serial frames. The ALSA stream completed.

A 64-bit-frame comparison set the MAX98506 ratio field to 64
and UAIF4's divider to 16 on the 49.152 MHz AUDIF parent. Two
playback/capture trials completed without detecting the ordered
speaker tones. During the second run, the CMU still reported the
internal UAIF4 parent and divider 16, while UAIF0 retained
divider 32. The SoC speaker pin's bit-clock samples tracked
1.536 MHz far more strongly than 3.072 MHz. The word clock
remained consistent with 48 kHz. This separates the divider
register from the observed pad rate.

Keeping UAIF4 fixed and additionally changing both the UAIF0
divider and its slot width restored strong phase agreement at
3.072 MHz while the measured word clock remained at 48 kHz.
Two standalone snapshots confirmed this, and the seven-second
silent playback completed. A tone playback with these settings
returned 337,920 capture frames, but recorded amplitudes were
zero at all three reference frequencies, including the baseline.
It is not a valid acoustic comparison at this setting. The result
demonstrates effective dependence on the UAIF0 configuration in
this topology. It does not show that this dependency explains the
original silence at the 32-bit frame setting, or that the amplifier
received the serial words. The temporary modules are withdrawn.

In a final isolated trial, held the UAIF4 and amplifier settings
fixed and changed the UAIF0 clock divider alone, leaving UAIF0's
16-bit slots in place and keeping the microphone PCM closed.
The speaker pad agreed with 3.072 MHz, and its word-clock edge
count rose from about 640 to about 1,270 over the same 6.7 ms
observation span, consistent with doubling from 48 to 96 kHz.
The seven-second nominal silent WAV reached PCM stop in about
3.54 seconds. Thus UAIF0 controls effective speaker timing in
this setup, including at least part of the frame pacing.
The diagnostic clock values were withdrawn, and R100's normal
audio configuration was restored.

### R100 one-variable comparison with the working kernel58 audio setup

The archived kernel58 PipeWire test played 523.25 Hz and 697 Hz in
sequence at 48 kHz. Reapplying the stricter timing rule to the archive
matches windows 3–5 and 6–9 respectively. On unmodified R100 the
same stimulus and capture through PipeWire completed the transport
checks, but matched only one window for the first tone and none for
the second. The old unordered detector also reported success once
with a silent reference on R100. Requiring two consecutive windows
per tone within the expected intervals rejected that silent control.
The test retained no PCM.

With the current Calliope trial, applied ASRC0 Off, On, then Off.
The SPUS readback was 0x2, 0x3, then 0x2 while the rest of the speaker
route stayed fixed. All three direct ALSA trials completed. None
matched the ordered reference. RDMA0 used `0x81000000..0x81004000`,
with 4096 bytes per period. Its fixed start address agrees with the
Samsung RDMA0 source. The read-only IOMMU audit matched four out of
four pages to the live ALSA ring in each run. In the same runs R100
WDMA1 used a dynamically assigned address. The Samsung driver
requests the fixed WDMA1 alias `0x82100000`.

A separate Off, On, Off address comparison kept ASRC0 Off and
mapped the same capture allocation a second time at the Samsung
WDMA1 alias. While it was selected, the WDMA1 bank read
`0x82100000..0x82104000`. All four pages matched the ALSA capture
ring, PCM finished, and the expected tone sequence was absent in
all three runs.

The playback ring comparison went from 16 KiB to 64 KiB and back,
holding the 4096-byte period, 48 kHz timing, RDMA0 start address
and native WDMA1 path fixed. The audit matched all 16 pages for
the 64 KiB ring and its RDMA0 end read `0x81010000`. ALSA playback
and capture completed at every size. The longer ring produced
only one above-threshold window for the second reference tone,
so the full ordered sequence was not recovered. The repository's
older vendor audio profile requests a 64 KiB buffer, but the
archived positive test does not include its negotiated period or
buffer geometry. The temporary modules were withdrawn.

### R100 native and Calliope PCM words at the speaker pad

Fed the same 48 kHz stereo WAV to native R100 and the optional
Calliope build, with the microphone PCM prepared first and running
during the snapshots. Playback and capture finished in both modes.
Both modes showed approximately 48 kHz word clocks. Native had
no high data bins in the silent interval or either nonzero test
interval. Calliope emitted zero during silence and reproduced
`0xfca9/0x014a` and `0x0357/0xfeb6` in the subsequent intervals.
The two channels decoded in the expected order with the one-bit
I2S delay.

The native mixer-format field read zero. In a one-variable native
comparison it was set to the Samsung 16-bit stereo encoding (9).
The setting read back during playback, but data stayed zero in
both nonzero test intervals. Restoring the field to zero produced
the same result. The diagnostic module was withdrawn.

This comparison confirms an upstream data loss in the native path.
The Calliope result accounts for the test words at the SoC pad;
the MAX98506 pin levels and analog output remain unqualified.
The earlier kernel58 acoustic capture has no matching pad trace.

### R100 speaker level comparison

On R100, used the optional Calliope path to play the same 7-second
48 kHz reference twice. Increased only PCM amplitude from 7,200 to
14,400 peak, about 6 dB. MAX98506 gain, block enable and global enable
read back as `0x67`, `0x93` and `0x80` in both streams. The Mac
output was not used. Both ALSA playbacks exited zero, and each
parallel microphone capture returned 337,920 frames with zero clipped
samples in the analyzed channel. Neither run reproduced the complete
900/1300/1780 Hz sequence in the expected intervals. The higher
PCM level did not qualify acoustic output. The test module was
withdrawn.

### R100 native speaker comparisons against Samsung controls

The Samsung ABOX source enables each active DAI bit clock and gate
at startup and uses a fixed RDMA buffer alias. The kernel58 UCM
selects OUT0 into SIFS1 and enables ASRC0. Compared those controls
on the native R100 PCM using the same known-word WAV and read-only
GPH0 pad sampling.

With native playback only, UAIF0 was idle and both speaker clocks
were low in the sampled windows. Enabling the UAIF0 SIFS0 pacing
route produced both the bit clock and a word clock near 48 kHz.
The data pad remained low during the nonzero test intervals. Turning
the pacing route off restored the earlier clock behavior.

In a separate comparison with microphone capture supplying the
active clock, changed only the RDMA0 alias from the driver's dynamic
allocation to the Samsung `0x81000000` and back. The live IOMMU
snapshot matched all four RDMA pages to the same ALSA ring for each
address. Both clocks were present, PCM completed, and the data pin
stayed low during both nonzero intervals in all three trials.

With UAIF0 pacing held on, applying the stock S16 stereo SPUS mixer
format changed the format readback to 9. It did not recover data.
Adding ASRC0 then caused an ALSA input/output error. On a repeat
with Off, On, Off and the mixer format and clock held fixed, the
off runs completed in about 4.55 seconds with 220 or more distinct
running hardware pointer positions. The on run stopped after about
0.37 seconds. The running hardware pointer stayed at frame 8 while
the application pointer stayed at frame 4104. No new IOMMU fault was
reported. This identifies the stall on this native setup when
enabling ASRC0 without the Samsung firmware setup. It does not
identify the amp-side fault when Calliope data is valid at the
SoC pin. The temporary modules were withdrawn.

### R100 amplifier DOUT and SoC speaker pin drive comparison

Using the opt-in Calliope PCM path, compared the MAX98506 digital
feedback output enabled, disabled, and enabled again. With TX
muted, the comparison cleared only the DAI DOUT enable bit; the
live input-selection register read `0xc8`, `0x48`, then `0xc8`.
DIN stayed enabled. Gain, block enable and global enable remained
`0x67`, `0x93` and `0x80`. The same low-level 48 kHz reference
completed all three playbacks. Each parallel capture returned
337,920 frames without reproducing the ordered 900/1300/1780 Hz
reference. This check does not support feedback DOUT as the
cause of silence in the tested setup.

Raw I2C reads during playback found `0x1f = 0x00`, matching the
Samsung board's divider low-byte override. The GPH0 BCLK, LRCLK
and DOUT pads were already muxed to function 2. Changed only the
drive-strength fields of those three pads from 0 to 1 and
repeated the same stimulus. The register read back `0x00005400`.
This kernel has module unloading disabled, so a separate
one-shot diagnostic restored and verified `0x00000000`. The
baseline, higher drive, and restored baseline playbacks each
completed and captured 337,920 frames. None reproduced the
ordered acoustic reference.

Rebooted to the installed R100 audio service and confirmed
WirePlumber and both ALSA devices. No diagnostic module or
audio service override remains active. The amp-side I2S
waveform and the boost and speaker-terminal signals remain
unmeasured.

### R100 MAX98506 trigger and ALC validation

Linux 6.18 ASoC's implicit trigger-time mute wrapper ignores errors
from the codec's unmute callback. Move amplifier startup and shutdown
into the MAX98506 DAI trigger. On startup the driver now reads the
speaker/boost and global enable bits and returns an error if a write
or read fails or the enables do not latch. On failure it attempts to
mute and power down. The prepare-time unmute leaves the amplifier
off until trigger. The gain and protection settings are unchanged.

The patch applied cleanly and the ARM64 module built with the exact
R100 release. A host fault simulation of the same functions verified
that a non-latching enable or a failed register read returns an
error and attempts both shutdown writes. A simulated global-disable
write failure still attempted to clear the power blocks. The device
rebooted with a codec module whose loaded build ID matched the build.
Only the installed codec module file was replaced. Its original
module was saved and verified separately.

On the native R100 ALSA path, three playback/capture runs completed.
Actual amplifier reads showed block/global enable at 0x90/0x80 in
each run and 0x00/0x00 before and after playback. Each run recorded
335,872 to 337,920 frames. The recordings did not reproduce the
ordered acoustic reference. Playback also completed through the
desktop's default PipeWire output.

The stock driver clears the ALC auto-mute bit at initialization.
A temporary single-bit comparison verified hardware readback of
0x92, 0x12, then 0x92 on R100. On both native ALSA and the opt-in
Calliope route all three acoustic captures completed and none
reproduced the reference. The original ALC setting was restored.

With the patched codec and the temporary Calliope playback route,
the controlled stream completed and captured 337,920 frames.
Block/global enable read 0x93/0x80 during playback and 0x00/0x00
afterward. No ordered acoustic reference was detected. That trial
boot also logged ABOX prepare errors (-EBUSY) and a close error
(-EPROTO) separate from the successful stream. Their specific cause
was not confirmed in that run. Rebooted to the normal native ABOX
driver with the verified patched codec and active WirePlumber.

### R100 user-space audio verification

With the checked MAX98506 driver loaded, a direct ALSA duplex test
completed and captured 337,920 frames. UCM's HiFi verb resolved Speaker
to `hw:Audio,0` and Mic to `hw:Audio,1`. WirePlumber was already
using these running devices but saved names from the old 4.4 card as
its configured defaults. Selected the two current built-in nodes with
`wpctl set-default` and verified the configured defaults after a
WirePlumber restart. The active audio processes mapped Ubuntu's
stock ALSA SPA plugin.

The updated desktop duplex diagnostic checks the native ALSA card and
capture PCM 1. It still supports capture PCM 9 on the 4.4 card. On
R100 the PipeWire tone playback exited successfully, and the test observed
194 playback and 226 capture pointer values. It retained 217,376 frames
after discarding capture startup. Hardware errors did not grow, and
there were no steady-state clipped samples or reported underruns.
The microphone did not detect the ordered 523.25 and 697 Hz reference.

A separate PulseAudio client test through `pipewire-pulse` linked
playback to the built-in speaker and capture to the built-in
microphone. It drained 115,200 silent playback frames and captured
163,200 frames, observing 98 playback and 99 capture hardware pointer
values. It reported no stream errors or steady-state clipping.
GNOME Shell's volume-control clients were present in the graph.
These checks verify the user-space audio route and driver transport.
Physical loudspeaker output remains unverified.

### R100 audio startup and desktop error handling audit

In the optional Calliope path, the PCM start mailbox exchange used to
wake the ALSA trigger as soon as the firmware consumed the command.
The trigger now waits for the RDMA0 running bit and a changed hardware
position. If neither establishes progress within 160 ms, the worker
runs its teardown and passes ETIMEDOUT back to ALSA. The internal
silent PCM probe also requires hardware movement. Built the ARM64
module for the exact R100 release. A host simulation of the startup
loop passed for DMA advancement, a stuck hardware position, a
changing position without the running bit, and an early stop.
The optional module was not installed on the handset for this check.

The MAX98506 driver checks the output power enables at trigger. Those
reads qualify the amplifier control path without measuring its clock or
serial input. The unresolved difference between the requested clock
multiplier and earlier MAX98506 clock readback was left unchanged.
Verified the native UCM endpoints on R100. Speaker and Mic resolved
to PCM devices 0 and 1 respectively, and both AIF1TX inputs read back
IN3L with the input high-pass filter enabled.

The desktop diagnostic now matches pw-top counters to the actual
selected node names, checks monitor and recorder status, and checks
new ASoC/amp/ABOX errors separately from general kernel faults.
On the handset Ubuntu's pw-record returned status 1 with empty
stderr on an intentional SIGINT. The diagnostic accepts that status
only after it sent SIGINT successfully and the recorder emitted no
error. The host suite passed seven tests, including rejecting an
unrequested status 1 or a recorder error during shutdown.

A two-tone run on R100 again produced no acoustic match. A separate
silent follow-up verified the corrected diagnostic. It observed
194 playback and 226 capture pointer values, 218,400 capture frames
after startup, zero hardware error growth, and zero new kernel faults
or audio errors. No raw microphone recording was retained.

### R100 physical speaker route selection

Samsung's dream2lte board routes the media speaker through ABOX
UAIF4 to MAX98506 at I2C address 0x31. It routes the receiver through
the separate CS47L93 HPOUT3/4 outputs, with UAIF0 as the codec link.
The R100 machine driver registers MAX98506 playback as PCM 0 and
CS47L93 AIF1 as capture-only PCM 1. Ubuntu's HiFi Speaker targets
`hw:Audio,0` and has no separate Receiver playback device.

The default PipeWire sink played the reference while a temporary
read-only module sampled amp blocks/global and the CS47L93 receiver
enable/status masks. The MAX98506 read 0x00/0x00 while idle,
0x90/0x80 in three running samples, and 0x00/0x00 after playback.
CS47L93 HPOUT3/4 enable and status masks read zero in all five
snapshots. The test confirms selection and power sequencing for
the bottom media speaker. It does not establish sound at that
speaker or test the unexposed receiver playback path. No persistent
routing or volume settings were changed.

### Samsung handset mixer and R100 receiver isolation

The stock Android `dev-handset` mixer route selects AIF1RX1 and
AIF1RX2 into HPOUT3L and selects HPOUT4 in OUT3 Demux. Its left-only
variant uses AIF1RX1 and leaves the second input disconnected. The
stock media loudspeaker instead uses DSM, SPUS OUT7 and SIFS1 to
UAIF4/MAX98506. The R100 lower speaker uses the same physical
UAIF4/MAX98506 endpoint by its native path.

On R100, the receiver demux initially selected HPOUT3 and both
HPOUT3L mixer inputs were disconnected. The CS47L93 AIF1 link is
capture-only. Tested the receiver analog route in isolation by
selecting HPOUT4 and the codec's own tone generator at -36 dB.
The MAX98506 remained off. In a separate muted readback the CS47L93
selected HPOUT4 (EP_SEL set), enabled SYSCLK and Tone Generator 1,
and read output configuration 0x8030 and raw output status 0x0030.
The ordinary output status remained 0x0000, so these reads do not
qualify physical sound. Restored demux, mixer input, gain and
switch values and confirmed the outputs returned to idle.

Samsung 4.4 and Linux 6.18 both continue the OUT3 Demux transition
after a failed initial enable-register read. The 6.18 path can then
use the unread `cur` value for restore. It can also report the mux
change despite a failed register write, since the final return is
derived from the DAPM update and the change flag. Readback confirmed
the actual HPOUT4 selection in this trial. There was no evidence
that this error path was taken. No codec driver changes were made.

### R100 receiver demux and Calliope playback position

The CS47L92 route control now checks the original output enable and
mono registers before writing. It disables OUT3, selects the new
output and mode, and restores the enable bits in that order. A failed
register operation returns its original errno and does not advance
the DAPM route. It attempts to restore the saved selection, mode and
enable state. The host fault simulation covered failing reads and
each switch write as well as success and a repeated identical route.

The exact-R100 ARM64 codec module was installed with a verified copy
of the original. The live build ID matched after reboot. With the
receiver muted, HPOUT4, HPOUT3 and HPOUT4 read back as 0x8000,
0x0000 and 0x8000 respectively. The default loudspeaker and
microphone remained on PCM devices 0 and 1. The installed codec
module remains in use.

Samsung's Calliope firmware programs RDMA0, including on variants
where the native speaker code uses RDMA7. The optional driver's
ALSA pointer and delayed period callbacks used the native RDMA
status for both paths. The updated compatibility patch uses RDMA0
status for Calliope playback, retains the configured native RDMA
status, and retains WDMA1 for capture. The patch applied on both
native route layouts and the exact-R100 ARM64 build passed.
A host simulation checked all three status offsets.

In a one-boot Calliope test using the RDMA7-backed native code, a
seven-second silent duplex test completed with 104 distinct ALSA
playback positions and 337,920 microphone frames. The firmware log
reported RDMA0 hardware progress without an IPC pointer update and
successful stop, free and close. This qualifies the corrected
hardware pointer path. It does not qualify acoustic playback.

Installed the model-specific UCM HiFi setting for HPOUT4 on R100.
After WirePlumber restarted, OUT3 still selected HPOUT4 and both
receiver digital switches read off. Speaker and Mic still resolved
to devices 0 and 1. The native desktop silent duplex test then
passed with 194 playback positions, 226 capture positions and zero
new ALSA hardware or audio kernel errors. The CS47L92 module and
UCM update remain installed. The one-boot firmware trial ended
with the native playback path as the default.

### R100 receiver PCM and separate output tests

Implemented a third PCM for the CS47L93 AIF1 handset receiver with a
separate Ubuntu Voice UCM profile. HiFi retains MAX98506 playback at
device 0. Voice uses receiver playback at device 2. Both profiles use
the existing microphone at device 1. The kernel serializes the two
playback routes over RDMA0/SIFS1 and shares UAIF0 clock and format
state between receiver playback and capture. It checks that the
receiver DMA advances before reporting trigger success.

A first RDMA1/SIFS0 prototype enumerated but failed to write PCM.
During its diagnosis an incorrect temporary MMIO probe accessed
the clock resource instead of the ABOX SFR resource and generated
a kernel exception. That probe was withdrawn. Subsequent builds
and tests used the Samsung alternate SIFS1 route and separate
Voice/HiFi profiles. PipeWire selected PCM 2 for Voice and PCM 0
for HiFi, with microphone PCM 1 in both profiles.

Ran the same time-coded reference separately on PCM 2 and PCM 0.
ALSA returned zero and the microphone captured 336,896 frames in
each run. During the receiver test, CS47L93 selected HPOUT4 and
asserted raw output state while MAX98506 stayed disabled. During
the loudspeaker test, MAX98506 read block/global enable 0x90/0x80
and the receiver raw state remained zero. Neither microphone
recording contained a statistically significant match (receiver
9/20 segments, p=0.335; loudspeaker 9/20, p=0.9725). PCM transport
and output selection passed; acoustic playback remains unverified.

The original R100 ABOX module was backed up. The ARM64 replacement
build ID was verified after installing and rebooting. Both playback
PCMs, the capture PCM and both UCM verbs remained available, with
HiFi/PCM 0 the default. The earlier MAX98506 and CS47L92 fixes
remain installed. The receiver patch targets the native R100
source through patch 0125.

With the receiver muted, an independent readback found GPH0-3
unchanged in the leading silence and changing more than 3,600 times
per sample during the nonzero stimulus. RDMA0 advanced and the
UAIF0 transmit bit was active. This measures activity on the SoC
codec bus and does not decode the I2S words or measure the transducer.

Initial Voice/HiFi switching left the microphone mixer disconnected
in both profiles. Moving the fixed primary-mic selection into the
verb initialization resolved it. PipeWire's final silent duplex check
passed in both profiles without new audio kernel errors or hardware
error growth. The test utility gained a receiver selector and passed
eight host tests.

Samsung's stock mixer also selects ASYNCCLK rate 1 for Output Rate 1.
R100 does not expose that mixer field through the 6.18 codec controls.
The combined clock-domain change was not installed or qualified.

### R100 receiver audibility and retained gain

The user heard sound from the upper receiver during the receiver-only
two-tone ALSA test at -18 dB codec gain. The MAX98506 PCM
stayed closed. Set Voice to the tested gain of 92/92 and verified
the setting during a normal PipeWire stream on PCM 2. The separate
loudspeaker listening test completed its PCM stream; acoustic
loudspeaker output remains unconfirmed.

### R100 dual-microphone loudspeaker timing comparison

Used the handset microphone and MacBook Pro built-in microphone
simultaneously with a seven-second, 48 kHz, time-coded stereo stream
(peak 12,000 of 32,767). Raw microphone samples were analyzed in
memory. The Mac microphone returned only zeros with the lid closed.
After the lid was opened it produced varying samples, and the
acoustic comparisons used that live input.

In the native baseline, playback completed with 368,640 handset and
556,800 Mac microphone frames, without a significant acoustic match
(handset p=0.0825, Mac p=0.7900). The native speaker data pad GPH0-7
did not change in the sampled tone intervals. Temporarily selecting
the same SIFS1 stream for UAIF0 as well as UAIF4 produced 4,023
GPH0-7 transitions in one active interval. It returned to zero
transitions in the later sample. Neither microphone matched the
reference in that trial (handset p=0.3975, Mac p=0.9275).

Replayed with SIFS1 sharing enabled before start in a one-boot
driver. The seven-second PCM buffer drained in 3.566 seconds.
GPH0-7 again changed during the first signal window, and was idle
in the later window. The handset match remained insignificant
(p=0.9225), as did the Mac match (p=0.6450). The timing change
makes sharing SIFS1 unsuitable as a permanent loudspeaker route.
The receiver driver and Voice profile were kept on disk.

The receiver-capable build also carried the trial Calliope loudspeaker
path. The final comparison kept the receiver muted and used the
same stimulus and both microphones. The Calliope PCM stream finished
in 7.514 seconds from application launch, and RDMA0 advanced with
successful firmware stop, free and close. GPH0-7 was inactive during
the initial silence and changed 3,990 and 4,005 times in the two
sampled tone windows. Both microphone paths captured data
(368,640 handset frames and 556,800 Mac frames, Mac peak 119
and no clipping). Neither detected the reference (handset
p=0.1550, Mac p=0.7575).

This comparison distinguishes the stalled or mistimed native SoC
data path from acoustic output. The firmware route restored sustained
activity at the SoC speaker data pad with normal transport timing.
The signal at the MAX98506 input, the amp's boost rail and voltage
at the speaker contacts remain unmeasured. Neither temporary driver
was installed as the default. The verified receiver driver and
Voice gain remain installed.

### R100 alternate SIFS2 loudspeaker transport

Samsung's ABOX mixer exposes both SIFS1 and SIFS2 to UAIF4.
Tested SPUS OUT0 through SIFS2 on the SM-G955N with the installed
R100 kernel. The receiver stayed on UAIF0. The MAX98506 uses the
PCM input and 32-bit stereo frame setting from Samsung's mono
board setup.

Changing only the loudspeaker mux during an active duplex stream
read back the expected route. Playback returned EIO after 0.938 s
and the data pad showed no transitions in the sampled windows.
The handset and MacBook recordings remained live, but the PCM
error makes this trial invalid for an acoustic comparison. The
one-shot probe could restore a stale mux value after ALSA had
already torn down the stream. Subsequent tests used the machine
driver to own the routing and cleanup.

A one-boot driver selected SIFS2 before triggering playback. The
seven-second silent reference returned EIO after 0.418 s in
standalone playback and after 0.392 s in duplex playback. In the
standalone run only one hardware pointer value was seen. The
duplex microphone still captured 368,640 frames. The output
failure therefore also occurs when SIFS2 is set before playback.

Removed the one-time driver override and rebooted into the
installed R100 modules. The identical silent stream completed in
7.066 s with 250 distinct hardware pointer values. Duplex playback
completed in 7.065 s and captured 368,640 frames. WirePlumber was
active and the separate receiver retained raw gain 92/92.
These are codec transport checks. Physical lower speaker output
and amplifier input and output voltages remain unverified.

### R100 Samsung MAX98506 control parity

Compared Samsung source at 54feaea9, the board data and the Android
media route with current R100. Samsung enables the UAIF clocks at
DAI startup, arbitrates the shared AUDIF rate, and enables UAIF
transmit at trigger. Its ASoC prepare path invokes the MAX98506
unmute callback. The codec enables the requested output mode,
speaker, boost and configured VI monitors and then sets global
enable. The matching Android route uses DSM, SPUS OUT7 and SIFS1
to UAIF4. R100 uses native RDMA0 and SPUS OUT0, and checks the
MAX98506 enable registers in the trigger callback.

Read uncached MAX98506 registers directly on R100 before, twice
during, and after a seven-second silent ALSA stream. All 128
reads succeeded and playback completed. Block/global enable were
0x00/0x00 at rest, 0x90/0x80 in both active samples, and 0x00/0x00
after playback. The amplifier kept the mono-board 32-bit frame
setting (0x1b=0x80), PCM input (0x2f=0x00), and DAC filter
(0x2c=0xd9). Compared with Samsung's source and board settings,
R100 used 0xc8 rather than 0xc0 for slot selection, 0x92 rather
than 0x12 for ALC configuration, and 0x00 rather than 0xf8 for the
boost limiter. The VI slot registers were zero and the VI ADCs
were off on the native path. The optional previous Calliope
comparisons applied Samsung's slot, ALC, limiter and VI settings
without restoring acoustic output.

The raw clock mode stayed 0x40 throughout. Samsung's source
requests an MDLL value of 0x06 in the low bits, and seeds those
bits in its cached defaults. The register has no matching uncached
read from a running Android or #58 speaker test, so the 0x40
observation does not identify a clock fault. Status and fault
registers 0x02 to 0x0a read zero in this silent test. This verifies
the R100 I2C control and enable sequence. It leaves amplifier DIN,
boost rail and speaker terminal output unqualified. The module
only read registers, then exited; WirePlumber stayed active.

### R100 Samsung MAX98506 board controls applied

Built patch 0132 on top of patch 0129 for the installed R100
kernel. Backed up the outgoing codec module with a SHA-256 record,
then installed only the codec module and rebooted. The running
module's build ID matched the installed binary. The receiver
remained on PCM 2 with gain 92/92. Microphone stayed on PCM 1.

On a seven-second ALSA silent stream, 128 uncached amplifier
reads succeeded through idle, playback and stop. The active
reads confirmed board slot mapping 0xc0, VMON/IMON 0x22/0x20,
DOUT Hi-Z mask 0xf0, ALC 0x12 and boost limiter 0xf8. The
speaker/boost/VI and global registers read 0x93/0x80 during
playback and returned to zero after stop. The programmed BCLK
source stayed selected and raw clock mode remained 0x40. The
0 dB stereo downmix (0x67) remains in use without a qualified
stock DSM feedback path.

Then played the seven-second coded reference with peak sample
12,000, captured 368,640 handset frames and 556,800 MacBook
frames, and read the UAIF4 pad during the tone windows.
ALSA completed in 7.097 s. The bit and word clock pads showed
activity, while the UAIF4 data pad had zero transitions in both
tone windows. Neither microphone reproduced the time-coded
reference (handset p=0.2375, Mac p=0.0950). The Mac recording
reported zero clipped samples. No raw recordings were kept.

The new codec settings remain installed, with WirePlumber
active and no new MAX98506 or ASoC error-priority messages.
The native ABOX path still fails to deliver the PCM sample
words at the SoC data pad in these windows. This change
qualifies the amplifier control settings and leaves physical
lower speaker output unresolved.

### R100 Calliope path with the native receiver and microphone

Built patch 0133 with patch 0131 for the exact R100 release. It
routes only the MAX98506 PCM through Samsung Calliope, leaving
the CS47L93 PCMs on the native routes. It also serializes
shared ABOX state and defers restoring the native microphone's
UAIF0 clock configuration when the microphone closes during
firmware playback. The ARM64 module built with the receiver
option and its loaded build ID matched the one-boot trial file.

With the Samsung MAX98506 settings from patch 0132, the coded
seven-second stream finished in 7.558 s. The lower SoC data
pad showed zero transitions in the leading silence and 3,971
and 3,925 in the two tone windows. The same pad stayed low in
both windows in the prior native R100 comparison. The firmware
logged RDMA0 progress and zero return values from stop, free and
close. The handset microphone captured 368,640 frames and the
MacBook microphone captured 556,800. Neither reproduced the
coded reference (p=0.3825 and p=0.1700 respectively).

Prepared the native microphone before starting Calliope, then
closed capture after 107,520 frames while playback was still
running. Playback finished in 7.544 s and the microphone opened
and recorded again after teardown. A separate test with the
microphone already running returned ASoC -EBUSY on speaker
prepare; the microphone completed recording. Native receiver
PCM 2 completed a silent playback with Voice gain still 92/92.

The firmware path restores lower SoC data activity, but acoustic
speaker output and capture-first duplex remain outstanding.
The trial did not change the installed ABOX module, and the
one-boot service override was withdrawn. The MAX98506 control
settings from patch 0132 remain installed.

### R100 Calliope duplex in both start orders

The earlier receiver-capable trial refused to start Calliope
while native microphone DMA was running. It also checked that
the CA7 was off before setting up any native PCM, including a
microphone opened after firmware playback already started.

The updated patch 0133 makes the receiver-capable host driver
hold shared UAIF0 clocks, format and ABOX power for both
streams. Calliope leaves the host's receive lane and clock
registers alone and controls only the shared transmitter and
its own route fields. The host and firmware updates serialize
register read-modify-write operations. The firmware-active
power check admits native capture while the local playback
worker owns CA7. The older trial interface keeps its idle-ABOX
precondition. Both ARM64 build modes compiled.

On the SM-G955N, the loaded module build ID matched the
one-boot trial. Direct ALSA captured 480,000 frames with the
microphone started first and both streams exited successfully.
Starting the speaker first collected 432,000 frames and the
microphone continued after speaker stop. Starting the speaker
first and closing the microphone early collected 144,000
frames and the speaker continued after capture close. Firmware
reported RDMA0 progress and successful stop, free and close in
all three cases.

Ubuntu PipeWire also started the silent playback while
recording. The test observed 155 playback and 228 capture
positions, collected 218,400 post-startup frames and found
no xruns, hardware error growth, or new audio or kernel
faults. Receiver PCM 2 separately completed silent playback
and Voice retained gain 92/92.

With handset capture active before starting the coded speaker
reference, playback completed in 7.541 s. The UAIF4 data pad
showed 3,971 and 3,936 transitions during the two tone windows.
The handset and Mac microphones captured 430,080 and 556,800
frames. Neither reproduced the coded signal. This qualifies
duplex PCM transport in both orders and leaves physical lower
speaker output open. The test mode remains opt-in.

### R100 earpiece capture on two microphones

Played the coded seven-second reference only through Voice PCM 2
at the existing -18 dB earpiece gain. Verified the lower speaker
PCM stayed closed throughout. Both streams completed and each
run captured 368,640 handset frames and 556,800 MacBook frames.
The MacBook microphone matched all 20 tone windows at both the
original digital level and a 1.55-times amplitude repeat, each
with empirical p=0.0025 and no clipping. The handset microphone
did not match the code reliably at either level (11/20,
p=0.1900 and 9/20, p=0.8300). This confirms external audibility
of the earpiece at its existing gain. Earpiece pickup by the
handset microphone was not resolved in this setup. No recordings
were kept. The original HiFi default and Voice gain were verified
after testing.

### R100 earpiece pickup and microphone noise isolation

Compared the same coded seven-second reference from the handset
earpiece and from the MacBook built-in speaker. Both microphone
recordings were analyzed in memory for each source. During the
earpiece run, the MacBook matched 20/20 windows at p=0.0025 and
the handset matched 10/20 at p=0.2550. Relative to each
microphone's own quiet interval, the target-tone band increased
53.7 dB on the Mac and 2.0 dB on the handset. The handset channels
were sample-identical and both AIF1 TX inputs selected IN3L.

The MacBook speaker reference was detected by both microphones.
The handset matched 18/20 windows at p=0.0025, with 5.6 dB
target-band lift. Its quiet capture was about -18 dBFS RMS
in both trials, without clipping. This confirms capture of a
strong acoustic reference while the earpiece code remains
unresolved in handset capture.

With no playback, a direct ALSA isolation test measured 4,148
PCM RMS counts at the regular IN3L gain. Temporarily reducing
IN3L digital gain by 24 dB reduced the measured RMS to 261.
Setting both AIF1 TX mixers to None produced exactly zero
samples. Restoring the original settings returned the quiet
RMS to 4,155. This localizes the quiet signal to the IN3L
microphone path at or before its digital gain, upstream of
the AIF1 TX mix and ABOX capture transport. These checks cannot
distinguish the digital microphone, its PDM clock and bias,
and the codec input setup. Both device settings were restored
and no raw recording was retained.

### R100 primary microphone PDM clock and noise

With unchanged IN3L digital gain, the current 3.072 MHz
setting produced about 4,160 PCM counts RMS of quiet input.
Temporarily setting 1.536 MHz lowered this to 3.94 counts.
Restoring 3.072 MHz returned the original noise. The two rates
are exposed by the standard ALSA IN3 OSR selector.

Compared both rates with the same coded reference from the
MacBook built-in speaker at 55 percent, down from 88 in the
earlier test. The MacBook reference was detected in both runs.
At 3.072 MHz the handset recorded 4,202.6 quiet RMS counts
and matched 11/20 reference windows (p=0.2700). At 1.536 MHz
it recorded 3.9 quiet RMS counts and matched 20/20 (p=0.0025).
The test restored the MacBook output device, volume and mute.

Added the 1.536 MHz setting to the native HiFi and Voice UCM
enable sequences and verified both against the handset mixer.
After reboot the default PipeWire source was the built-in
microphone on PCM 1, with 1.536 MHz selected. A quiet PipeWire
capture returned 104,448 frames with 14.23 RMS counts and
zero clipping. The upper receiver then played the same coded
reference. Both microphones detected all 20 windows (each
p=0.0025). The receiver and IN3L gains remained at the original
values. No raw recordings were kept.

### R100 loudspeaker retest after the microphone clock fix

Replayed a seven-second coded tone through lower speaker PCM 0
with the updated 1.536 MHz microphone setting and the receiver
muted. The verified Calliope duplex module completed playback
in 7.568 s. The recording did not match the tone on the handset
or MacBook. Three read-only hardware samples showed sustained
SoC data activity on GPH0-7 and MAX98506 block/global enables
of 0x93/0x80. UAIF4 receive status stayed 0x2 and WDMA3 and
WDMA4 status read zero.

A second one-boot comparison requested firmware VI Sensing and
sampled Samsung DSM power parameter 136 during the same nonzero
audio. At the owner's request only the handset microphone was
captured in that run. Playback completed in 7.564 s. The
microphone captured 430,080 frames, with approximately three
quiet RMS counts per 250 ms window after the initial 0.5 s.
It did not match the tone (p=0.7450). UAIF4 data activity and
amplifier enables remained present. Firmware acknowledged the
sensing request, but all four returned power values were zero,
the receive status remained 0x2, and neither feedback DMA ran.
The firmware's 286 MHz MIF request was observed without
changing that clock.

The Samsung speaker pin group describes three pins and provides
no separately verified feedback-pin mapping here. The register
and DMA readings therefore do not qualify physical amplifier
input, boost voltage or speaker terminal output. The VI module
and both boot overrides were removed. The receiver gain and
microphone clock change were retained. No raw recordings were
kept.

### R100 sustained loudspeaker stimulus and amplifier monitoring

Sent a repeating 900/1300/1780 Hz reference to lower speaker
PCM 0 with peak PCM alternating between 4,000 and 12,000 every
five seconds. The receiver stayed muted and only the handset
microphone was recorded. The program contained no silent test
blocks. The firmware reported an active sensing session.

Both 30-second runs completed but logged one ALSA underrun
each. The first stream ended about 17.24 seconds after RDMA0
start and ALSA reopened it for the remainder. A shorter
15-second run completed without an underrun and firmware
reported successful stop, free and close. The trace captured
835,584 handset frames without identifying the coded reference.

In that uninterrupted run, six amplifier snapshots showed
MAX98506 block/global values 0x93/0x80 and SoC data-pad
transitions in every window. Fault/status registers 0x02
through 0x0a read zero. The firmware returned zero for all
eleven DSM power queries, including both PCM levels. UAIF4
receive status stayed 0x2 and both monitored feedback DMA
channels stayed idle. These data confirm sustained SoC
transmission and amplifier control state. They do not
establish reception at MAX98506 DIN or actual analog power.

Returned to the installed R100 ABOX module, verified WirePlumber,
1.536 MHz microphone clock and receiver gain 92/92. No raw
recordings were retained.


### R100 playback XRUN on Calliope boot gear release

An R100 one-boot module recorded ALSA application and hardware frame
positions, RDMA0 status and Calliope completion. The 30-second speaker
fixture reproduced the interruption after about 17.22 seconds. Sampling
before the failure gave an ALSA hardware-position rate of about 48,005
frames per second for the 48 kHz stream. The driver reported 4,096 frames
queued when it stopped. The firmware had sent ABOX_CHANGE_GEAR with
gear 12 and boot request ID 0xb00d. The PCM loop returned -EPROTO, then
the PCM worker stopped the stream as XRUN.

A second one-boot module acknowledged this exact release without changing
the active CA7 clock. It received the release at about 17.22 seconds
and played the full waveform as one stream. Host wall time was 30.518
seconds, including startup. There was no XRUN and firmware stop, free and
close all returned zero. The same logic built in the repository helper,
and all eight desktop audio tests passed. This trial establishes the
cause and fix for the reproduced stream interruption. Audible lower
speaker output remains unverified. No microphone recordings were retained.

### R100 Sound device labels

On the handset, WirePlumber exposed two output routes and one input route.
Switching to Voice selected Earpiece PCM 2, and returning to Standard
selected Bottom Speaker PCM 0. Microphone capture stayed on PCM 1 with
both configurations. This verified route selection and exported labels.


### R100 MAX98506 input level and acoustic comparison

Ran the 30-second lower speaker reference on the one-boot Calliope
module with the PCM boot gear release fix. The stream completed in
30.497 seconds from the launcher with no reported XRUN. RDMA0 moved
through the ring and firmware stop, free and close returned zero.
Both channels of the handset microphone failed to match the ordered
tone reference. No acoustic recordings were retained.

Checked the MAX98506 over I2C during playback in 35 samples. The probe
verified the original ALC threshold register (0x0a), then enabled ALC
with threshold fields 0 and 31, reading back 0x20 and 0x3f. ALC
auto-mute stayed disabled (configuration 0x12). Block and global
enables stayed at 0x93 and 0x80. Live status and flag registers 0x03,
0x04, 0x09 and 0x0a were zero for all samples. The original threshold
read back after restoration. Gain and boost settings were not changed.

Earlier decoded words establish the signal at the SoC pads in
Calliope mode. This comparison found no positive response from the
amplifier level detector to support reception or actual speaker drive.
The zero flags cannot distinguish a missing or undecoded signal at
the amplifier from a power or output stage problem. Local electrical
measurement of DIN/BCLK/LRCLK, the boost rail, and differential
output at the speaker contacts remains the outstanding check.


### R100 Ubuntu desktop applications and paired #58 speaker check

The official ChatGPT 26.1120.41243 ARM64 package installed on Ubuntu
24.04. The original R100 returned ENOSYS from madvise and ChatGPT
terminated with SIGTRAP. An R100 image with CONFIG_ADVISE_SYSCALLS
enabled returned success for the syscall. In the regular Ubuntu user
session, the package displayed its sign-in screen with native Wayland.
The user launcher selects Wayland. Firefox handles HTTP and HTTPS and
ChatGPT retains the codex callback. Tailscale 1.104.7 ran with a
loopback SOCKS5 proxy in userspace mode. The service reported
NeedsLogin. The kernel lacks the netfilter path needed by its default
backend. Neither app was authenticated during validation.

Used a verified full R100 BOOT rollback image and performed a BOOT-only
temporary #58 comparison on the same handset. The matched PipeWire
stimulus used 523.25 Hz followed by 697 Hz. R100 completed PCM transport
with 191 distinct playback positions and no matching acoustic windows.
Two #58 trials each completed with 188 distinct playback positions.
The handset microphone matched windows 3-5 and 6-9 in both trials.
No microphone recordings were retained.

Read MAX98506 directly with I2C combined register reads on #58. The
amplifier global enable moved from 0x00 to 0x80. The 17 enabled samples
agreed on 0x1a=0x40, 0x1b=0x80, 0x20=0x42, 0x21=0xc0, 0x2d=0x01,
0x36=0x90 and 0x37=0xf0. The regmap cache reported 0x46 for 0x1a.
The physical chip's 0x40 matches R100, so that readback does not
explain the failure. The #58 ALC live status was zero despite acoustic
output. The #58 playback log recorded a 6.144 MHz AUDIF request,
1.536 MHz bit clock and 48 kHz stereo S16 playback.

After verified rollback to R100, a 30-second one-boot Calliope trial
compared the original 0x37=0x00 with the #58 request 0xf0 and then
restored 0x00. Direct reads confirmed each transition. The R100 streams
used 0x2d=0x67, 0x36=0x93 and 0x38=0x80. Both kernels read 0x06=0x40
during the active samples. The #58 boost register setting alone did not
recover the coded acoustic reference on R100. These are digital reads,
with no independent boost rail or speaker-terminal voltage measurement.


### Synchronized #58 and R100 speaker trace

Booted the verified #58 image temporarily on the same handset, then
restored the full R100 BOOT image with the memory-advice fix. Both
desktop tests used the same 48 kHz S16 stereo fixture and volume. The
#58 microphone recording detected the 523.25 Hz and 697 Hz tones in
order. R100 did not detect either tone above the quiet baseline.

A temporary sampling module read the direct amplifier registers, ABOX
PCM and routing registers, CMU dividers and GPH0 pad readback during
playback. Clean pad windows on both kernels agreed with 48 kHz frame
clock and 32 bit clocks per frame, about 1.536 MHz. The #58 AUDIF
divider register was 0xbf with a driver rate of 6.144 MHz. R100 read
0x17, consistent with 49.152 MHz on the same PLL. The UAIF4 format
register matched (0x0984f000). #58 used SPUS ASRC0 enabled, RDMA0
period 0x2000 and SPUM 0x12/0x900. R100 native read SPUS ASRC0 off,
RDMA0 period 0x1000 and SPUM 0x00/0x901.

The GPIO sampling method reported no GPH0-7 data transitions even
on #58 during successful acoustic playback. The captures therefore
qualify pad clock timing and do not qualify the I2S sample words at
the amplifier. The separate R100 Calliope path did show data transitions
in the pad readback. This is not an electrical measurement of MAX98506
DIN or speaker output.

On #58 direct I2C reads observed amplifier global enable before
UAIF4 TX by about 5 ms. The R100 native trace observed UAIF4 TX
first, with global enable following about 12 ms later. A one-boot
R100 DAI-link trigger-order change ran the codec start before the
PCM component start. The first active sample showed global enable
already set. It did not recover either acoustic tone.

In a second R100 comparison, PipeWire did not start the optional
Calliope RDMA stream. A direct ALSA run used the same WAV and
started RDMA successfully. The test temporarily matched #58 raw
values 0x2d=0x01, 0x36=0x90 and 0x37=0xf0 and verified them over I2C
with global enable 0x80 and advancing RDMA. R100 again did not
reproduce the ordered tones. The temporary settings and the original
driver were restored. Microphone samples were analyzed in memory and
not retained.


### R100 AUDIF and UAIF4 divider comparison

The Samsung Exynos8895 clock data lists AUDIF as the parent of the
UAIF0 and UAIF4 dividers. On the handset, #58 used AUDIF register
offset 0x1800 value 0xbf (divide by 192, 6.144 MHz). R100 used
0x17 (divide by 24, 49.152 MHz). The synchronized playback and
capture measurements above saw the same approximately 1.536 MHz
bit clock on both kernels.

On R100, replayed the same five-second 48 kHz S16 stereo WAV through
the native ALSA PCM (hw:0,0, period 1024 frames, buffer 4096 frames)
in three playback-only runs. Capture was closed and Calliope/DSM was
disabled in all three. The test modules were built against the
running kernel and the modified divider fields were read back.

| AUDIF divider | UAIF4 divider (offset 0x1838) | ALSA result | Sampled TX-active interval |
| --- | --- | --- | --- |
| 24 (production R100) | 32 | Exit 0 | 5.056 s |
| 192 | 32 | Exit 1 | 0.272 s |
| 192 | 4 (field 0x3) | Exit 0 | 5.056 s |

With the UAIF4 divisor unchanged, the lower parent rate also lowers
the derived UAIF4 rate by a factor of eight. The paired settings
preserve the 1.536 MHz divider target. The paired run showed RDMA0
progress and amplifier global enable. GPIO pad polling reported no
word-clock edges in the playback-only runs, including the control,
so this experiment establishes PCM transport with the paired
dividers. The electrical I2S signal at the amplifier, acoustic
output and duplex behavior under the paired settings remain
unverified. The trial restored the original divider fields on stop.


### R100 boot-time #58 AUDIF profile

Patch 0134 programs AUDIF to divide by 192 and UAIF0 and UAIF4 to
divide by 4 while ABOX is idle. The common clock framework reports
6.144 MHz AUDIF and 1.536 MHz for both UAIF dividers. The inherited PLL
reports 1,179,648,040 Hz. Divider field readbacks are checked before the
clock provider is published. The initial trial used cached clock rates
during verification. The final module refreshes the clock tree after
programming the dividers and checks the refreshed rates.

Five seconds of direct ALSA speaker playback and six seconds of
simultaneous handset microphone capture both returned zero. Capture produced
1,152,000 bytes, the full stereo S16 buffer at 48 kHz. Nine GPIO
sampling windows reported a frame clock close to 48 kHz. Playback
DMA advanced and direct amplifier reads showed the global enable bit.
The capture did not reproduce the 523.25 Hz or 697 Hz acoustic reference.
The acoustic result still matches the R100 speaker defect.

The R100 handset loads the clock provider from its kernel-specific
updates directory with `kernel58_audif=1`. The existing speaker
module continues to provide Bottom Speaker, Earpiece, and Microphone.
The original clock module stays installed under the normal kernel
module directory. To revert the profile, remove
`/etc/modprobe.d/g955n-audif-k58.conf` and the module override at
`/lib/modules/6.18.0-g955n-usb-r100/updates/g955n-audif-k58/g955n-abox-power-test.ko`,
refresh module dependencies for that release, and reboot.


### Lower speaker comparison with the applied #58 AUDIF profile

Replayed the same five-second, 48 kHz stereo fixture through the
lower speaker at the same PipeWire volume on the same handset. Both
applications completed on the baseline R100 and on the temporary #58
BOOT. The handset microphone picked up both expected frequencies in
order on #58, with observed 523.25 Hz and 697 Hz amplitudes of about
48 and 116 counts respectively in the sampled windows. R100 stayed
at or below 0.04 counts in those windows. No PCM recordings were kept.

Compared two active-playback snapshots per kernel. All 15 sampled
ABOX CMU registers agreed, including the PLL, AUDIF, UAIF0 and UAIF4
muxes, dividers and clocks. UAIF4 control and format matched at
0x01000005 and 0x0984f000. GPH0-5 through GPH0-7 had the same mux,
pull and drive fields. GPH0-0 was muxed and active on #58 only.
Samsung defines that pin as the codec MCLK. The MAX98506 selected
BCLK in both runs. The two direct amplifier dumps matched in 28 of
31 registers from 0x1a through 0x38. The active differences were
0x2d=0x01/0x67, 0x36=0x90/0x93 and 0x37=0xf0/0x00 for #58/R100.

In two temporary native R100 trials, replayed with the same test
settings and with the five SPUS banks at offsets 0x220–0x230 set to
the live #58 values. With ASRC0 enabled, the amplifier enabled
normally but RDMA0 stayed at 0x80000020 and the PipeWire stream
stalled. The test processes were stopped after the timeout. With
ASRC0 bypassed, playback completed and the microphone captured
258,048 frames with no time-ordered acoustic reference. The latter
test verified all five bank values during playback. These trials
show that the #58 register image depends on more of the #58 ABOX
setup than these SPUS controls alone. They do not identify which
remaining difference causes the original R100 silence.

The original R100 BOOT was restored with a full partition hash
readback. The temporary speaker modules were removed. The applied
6.144 MHz AUDIF profile is retained. Both kernels had low readback
on GPH0-7 in this comparison, including the audible #58 run.
Therefore this GPIO method cannot decide whether valid serial words
reach MAX98506 DIN. This test did not measure DIN at the amplifier,
boost voltage, or differential output at the speaker contacts.


### R100 Calliope with ASRC0 and the #58 SIFS1 route

Compared the previous native ASRC0 stall with the Samsung firmware
route. The kernel58 UCM selects ASRC0 On, SPUS OUT0 to SIFS1, and
SIFS1 to UAIF4. The earlier opt-in R100 firmware path selected SPUS
OUT7 for SIFS1 even with ASRC0 enabled. Patch the Calliope ALSA
module to select the #58 route, send the 48 kHz rate and SIFS1 format
through the vendor mailbox, and issue the firmware PCM preparation
and trigger. Keep UAIF0 available for microphone capture. Leave
the unused SIFS0 mixer format and UAIF4 receive disabled in this mode.

With AUDIF at 6.144 MHz, the final ARM64 module verified ASRC0 and
SIFS1 source selection after the firmware trigger. During playback,
the simultaneous readbacks matched #58 at route 0x40=0x00020000,
SPUS 0x200=0x00000001 and 0x204=0x00000000, and UAIF4 control
0x540=0x01000005. RDMA0 progressed throughout both five-second
direct ALSA runs and the stop, free and close commands returned
zero. Both eight-second microphone recordings returned zero with
1,536,000 bytes in each. No PCM samples were retained.

The same short transient appeared in one 250 ms window of both
the silent and coded runs. The coded play did not reproduce the
ordered 523.25 Hz and 697 Hz tones. The test qualifies ASRC0
transport on this firmware configuration. It does not isolate
which firmware initialization step is required, establish the
electrical signal at MAX98506 DIN, or resolve acoustic output.

Removed the one-boot override after the final test. The temporary
module is still loaded in that boot. The next boot selects the
installed audio module with the 6.144 MHz AUDIF profile.


### R100 #58 RDMA geometry, amplifier, and codec mux comparison

The receiver-capable build applies patch 0135. The opt-in #58 ASRC0
speaker route now negotiates eight 8 KiB periods in a 64 KiB buffer.
The live RDMA0 registers matched #58 during playback: start
0x81000000, end 0x81010000 and period 0x2000. The ALSA period
callback uses the negotiated size. Native playback, the receiver
and the microphone retain their original buffer geometry.

Five seconds of direct 48 kHz stereo playback and eight seconds of
concurrent handset capture completed with the larger buffer. With
the same geometry, separately matched the live #58 amplifier gain,
block and boost registers at 0x2d=0x01, 0x36=0x90 and 0x37=0xf0.
Direct reads confirmed these values while the global enable was
0x80. Then repeated with the GPH0-0 codec MCLK mux set to the #58
function as well. The amplifier settings and mux were restored
and their live return was logged. All three captures contained
384,000 frames and did not reproduce the ordered speaker tones.
Raw recordings were not retained.

With the amplifier and mux matched, 69 out of 71 sampled register
entries agreed with #58 at the same playback stage. The two
remaining differences were capture-side SPUM 0x300 and 0x304.
A separate R100 capture trial set them during preparation to the
#58 fields (0x12 and 0x900). Playback still completed. Capture
failed with EIO and zero bytes, so it could not qualify acoustic
output. The later playback snapshot showed 0x300=0 and
0x304=0x900 after capture had stopped. The SPUM trial was removed
and normal microphone capture verified in the codec MCLK trial.

The ARM64 standalone diagnostic also compiled. The temporary
service override was removed. The current boot retains the
tested ASRC0 and 64 KiB trial module. The standard R100 module
loads on the next boot. The electrical signal at the MAX98506
input and the acoustic lower speaker output remain unverified
and unresolved respectively.


### Reviewed lower-speaker data-path and PMU comparisons

An independent evidence review and a Samsung/R100 source review
cross-checked the earlier lower-speaker results. The earlier known
I2S words came from the optional Calliope OUT7 path with UAIF0 TX
and UAIF4 RX enabled, so they did not qualify the ASRC0/OUT0 path.
RDMA progress and matching control registers cannot establish the
sample data at the amplifier.

Replayed the same asymmetric stereo pattern with zero sections
and the constant pairs 0xfca9/0x014a and 0x0357/0xfeb6. A
read-only probe found all 16,384 sampled ALSA ring frames equal to
the expected nonzero sample pairs in multiple active ASRC0/OUT0
windows. On the same device boot, the ASRC0/OUT0 path and that
path with UAIF0 TX and SIFS0 pacing added both showed clock activity
and no changes on GPH0-7. Switching to the Calliope OUT7 path with
the same 64 KiB ring and stimulus reproduced both expected sample
pairs in the folded GPH0-7 reads, along with zero sections. GPH0-3
had nearly identical edge counts in the OUT7 run. This compares
the SoC readback paths and cannot establish the waveform at DIN.
The same OUT7 setup completed a separate two-tone playback and
microphone capture without the two ordered acoustic peaks.

The Samsung source restores RDMA synchronizers after boot. Sending
PCM_SYNCHRONIZE (21) for RDMA0 to itself before PCM OPEN obtained
acknowledgment. OUT0 still had the expected ring words and no
GPH0-7 changes. No playback repair was confirmed from that command.

The #58 reference again produced the two ordered tones, recording
from its verified internal microphone PCM (WDMA1 on device 9).
The extra RDMA registers 0x1004, 0x1014 and 0x101c matched R100
at 0, 0x81000000 and 0. MAX98506 0x3a matched at 0xf8. The PMU
registers 0x1208 and 0x3048 both read zero. The GPIO mode at 0x1308
read 1 on #58 and 0 in both R100 playback paths.

Temporarily performed the vendor ABOX pad release after CA7 start:
set bit 28 at PMU 0x3048 and then bit 0 at 0x1308. Both accesses
succeeded and the active 0x1308 readback changed from 0 to 1.
Tested ASRC0/OUT0 and Calliope OUT7 with the release applied.
Both ALSA playbacks and 384,000-frame microphone captures completed.
Neither reproduced the ordered speaker tones. OUT0 still showed
zero GPH0-7 transitions. Removed the synchronization and PMU test
modules and restored the previously tested ASRC0/64 KiB setup.

No PCM recordings were retained. There is still no independent
electrical measurement at MAX98506 DIN, BCLK or WS under both #58
and R100. A matched bench measurement would distinguish delivery
to the amplifier from its boost and output stages.


### MAX98506 I2C transactions during ALSA playback

A temporary observer on the Exynos I2C adapter recorded outgoing
messages addressed to MAX98506 at 0x31 and the adapter return
values. The observer forwarded the original transactions and
restored the adapter callback after capture. The trace window
starts before UCM selection and ends after PCM teardown. It does
not cover cold boot or the first codec probe. One-byte write
messages in combined reads only select a register and are counted
separately. All recorded transfers returned the expected number
of messages.

Used the same five-second, 48 kHz stereo S16 WAV on the same
handset. Playback and parallel handset capture succeeded on all
three runs. #58 and R100 ASRC0 used the same 64 KiB ring and
8 KiB periods. R100 default used its supported 16 KiB and 4 KiB
geometry. The observed writes are register/value byte pairs.

| Configuration | Value writes | Read selectors | Final enable sequence | Stop sequence |
| --- | ---: | ---: | --- | --- |
| #58 | 7 | 0 | `36 80` → `36 90` → `38 80` | `38 00` |
| R100 default | 18 | 9 | `1a 46` → `36 93` → `38 80` | `38 00` → `36 00` |
| R100 ASRC0 | 19 | 34 | `1a 46` → `36 93` → `38 80` | `38 00` → `36 00` |

Before enable, #58 wrote gain `2d 00` then `2d 01` during UCM
selection. Both R100 runs wrote `2d 67` during stream setup.
Only the R100 ASRC0 run wrote `36 03` during preparation.
The final block-enable and global-enable writes were submitted
about 0.10 ms apart on #58 and about 4.0 ms apart on both R100
runs. Earlier direct amp snapshots showed `37=f0` on #58 and
`37=00` on R100. None of these captured playback runs wrote
register 0x37. Its value difference is a pre-existing register
state observed by readback.

This test confirms different I2C command sequences. It does not
test acoustic output or measure the amplifier's incoming I2S
PCM. The observer modules were removed by reboot. The handset
was returned to the previously verified R100 ASRC0 trial state.


### Stepwise MAX98506 parity on the R100 ASRC0 path

On the same R100 boot ran one control and four cumulative playback
trials with a matched five-second 48 kHz S16 stereo fixture, ASRC0,
and the #58-size RDMA0 buffer. The temporary codec first wrote
gain 0x01 instead of 0x67, then also issued the vendor block writes
`36 80` and `36 90` before `38 80`, then omitted the R100 trigger
write `1a 46`, and then also set the boost register to 0xf0.
Each change was observed in the actual I2C transfer. After the
boost trial, playback teardown restored the saved value with
`37 00`. All five playbacks and seven-second microphone captures
returned zero, with 336,000 captured frames each. None reproduced
the ordered 523.25 Hz and 697 Hz reference.

Replayed the cumulative variant twice on one-boot speaker modules.
The first changed the ASoC start order so amp global enable preceded
the firmware RDMA0 programming log by about 12 ms. The second
preserved that start order and skipped the Calliope VI monitor setup
on the transmit-only #58 route. The latter removed the previous
`36 03` write from the trace. Both duplex runs completed with
336,000 microphone frames and no matching acoustic tones.

These captures tested the selected commands and their order.
The gap from the final block write to global enable remained
about 4 to 8 ms in the matching-sequence trials, compared with
about 0.10 ms in the earlier #58 capture. Samsung's Exynos
adapter driver defaults to 400 kHz on the board's HSI2C node.
The R100 binding does not set clock-frequency and the Linux
6.18 adapter driver defaults to 100 kHz. Those are source and
configuration values, not measured bus rates or evidence that
the bus timing causes silence. The cold-init and teardown write
sequences were not matched in these tests.

Raw microphone recordings were not retained. No temporary codec
or diagnostic speaker changes were kept. The handset returned to
the ASRC0 comparison configuration with the installed MAX98506
codec module.


### R100 MAX98506 I2C fast-mode and shutdown parity

Booted R100 with a DT-only change on the MAX98506 adapter under
USI3. The kernel and initramfs payloads match the preceding R100
boot image. The live DT contains `clock-frequency = <400000>`.
Read back the updated BOOT and verified the protected partitions
through the model-specific TWRP path.

Replayed the 48 kHz coded reference on the same ASRC0 and 64 KiB
path at 400 kHz with the R100 control settings and the cumulative
#58 amplifier settings. Both playback and capture completed.
Submission intervals from the final block write to the global
enable were 0.242 ms and 0.237 ms respectively, compared to
4–8 ms in the previous cumulative trials and about 0.102 ms
on #58. The bus speed is the live controller configuration.
The interval is measured at software transfer submission.

In a separate one-boot experiment, retained codec-first start
and omitted VI monitor preparation. A direct 0x38 write removed
the intermediate read. The block-to-global submission intervals
were 0.096–0.100 ms. The active sequence was `36 80`, `36 90`,
and `38 80`, before firmware RDMA0 start. Also used only `38 00`
at stop, preserving the blocks and 0xf0 boost for the next stream.
The warm repeat was acoustically silent by the ordered-tone test,
as was the direct-write trial. The warm pair both completed
playback and capture. Only the second warm recording was analyzed
because both runs used the same temporary capture filename.
The final control restored blocks-off and the saved boost value.

Removed the temporary codec and speaker variants. Retained the
400 kHz DT change and verified the original codec and previous
ASRC0 comparison setup. The matched enable timing and warm
teardown do not account for the observed lower speaker silence.
The cold-boot codec initialization and signal at the amplifier
I2S input remain unverified.


### MAX98506 first-probe writes and identical ALSA input

Rebooted the same SM-G955N into R100 with the 400 kHz controller
DT and the one-boot Calliope ASRC0 64 KiB playback path. A passive
I2C adapter observer started before the modular MAX98506 probe and
recorded the revision read before the first register-data write.
For #58, rebuilt the reference kernel with logging in the I2C core
for successful transfers to adapter 3 address 0x31. The built-in
driver read revision 0x80 before the first write. The #58 probe uses
the existing reference DT and built-in initramfs. The capture covers
Linux from first probe, with no measurement of power-rail discharge
or pre-kernel transactions. Single-byte read selectors are excluded.

First #58 initialization, 23 successful writes from 1.304 to
1.307 seconds after boot, in observed order:

```text
38:00 20:02 21:c8 27:ff 28:ff 29:ff 2c:d9 2a:f0
2d:60 2f:02 34:12 36:03 36:13 37:00 3a:f8 1a:46
22:20 23:20 22:22 1f:00 21:c0 2d:14 2f:00
```

R100 makes no two-byte register writes during the module revision
read or DAI bind. Its first 13 setup writes land at 13.505–13.506
seconds, followed by `36:03` and `36:00` during stream prepare and
shutdown. The same 15 writes repeat once in the captured R100
startup window. `1a:46` first appears later in the R100 session
when enabling playback.

```text
38:00 1b:80 1f:00 20:42 21:c0 22:22 23:20 2a:f0
2c:d9 2f:00 34:12 3a:f8 2d:67
```

The initialization itself differs, including the intermediate
format and slot values, Hi-Z writes at 0x27–0x29, gain, block
enable and the boost configuration at 0x37. Later #58 writes
from desktop or audio service activity are separate from probe.
During the matched playback, the observed #58 enable sequence was
`36:80 36:90 38:80`; R100 wrote `1a:46 36:93 38:80`. That
difference is specific to the software setup used here. Earlier
R100 trials already reproduced the selected #58 enable writes
and timing without reproducing its acoustic result.

Played the same SHA-256-verified, 48 kHz stereo S16_LE WAV via
direct ALSA `hw:0,0` on both kernels, with a 2,048-frame period
and 16,384-frame buffer. The fixture contains tones at 523.25 and
697 Hz plus two asymmetric left/right word patterns. Playback and
parallel handset microphone capture both exited successfully on both
kernels, each capturing 384,000 stereo frames. The expected ordered
tone windows were present in the #58 recording and absent in R100.
The R100 RDMA ring contained the exact asymmetric patterns, including
full 16,384-frame windows of each. Read-only SoC samples fitted about
48 kHz on both kernels, with GPH0 mux values `22222222` on #58 and
`22222220` on R100. The GPH0-7 data readback stayed low in all nine
windows on both kernels, including the audible #58 run. This
readback cannot establish the serial words at the MAX98506 DIN pin.
An external measurement of DIN, BCLK and LRCLK remains outstanding.

The trial recorded the difference and made no permanent audio
driver or settings change. Raw microphone recordings are not
retained.


### SM-G955N Tailscale kernel-mode network validation

R100 lacked IPv4 and IPv6 policy rules and the netfilter Netlink
protocol. An isolated live TUN module test created and removed a
TUN interface, but this did not add policy routing. A boot image
with TUN, policy routing and nftables then booted with its own
module release. Tailscale reported Operation not supported when
installing connection-mark rules. Enabling NF_CONNTRACK_MARK in
the next build removed that health error.

Booted 6.18.0-g955n-usb-r100-vpn2 using the unchanged board DTB.
Bootloader, recovery and calibration partitions were preserved
and BOOT was read back. Checked the new UFS and Wi-Fi modules,
internal audio endpoint registration, active display services and
the existing 400 kHz audio I2C DT setting. With the authenticated
Tailscale account and its existing DNS and routing preferences,
the service installed IPv4/IPv6 policy rules and nftables chains,
including conntrack mark rules, without a Tailscale health
warning. The Mac connected directly by Tailscale ping and SSH
to the handset. After a normal reboot the Mac reconnected over
SSH through tailscale0, with Tailscale, GNOME and Wi-Fi active.


### R100-vpn2 short power-key display toggle

On the SM-G955N, injected three paired short presses through the
GPIO input device used by the installed power-key service. In
each cycle the DECON connector disabled and enabled, the GNOME
session stayed locked on tty2, and Tailscale stayed available.
The boot ID was unchanged. No suspend or shutdown request was
logged. An injected long press opened the shutdown confirmation,
which was dismissed without authorizing shutdown. Host tests
passed for the power-key handler and native root filesystem profile.


### R100-vpn2 DECON screen-off scanout

On R100-vpn2, short presses reached the display-only path without
a new system suspend, yet the DRM disable callback selected the
firmware framebuffer at 0xcc000000. Built the opaque black
scanout module against the exact running kernel, installed it as
a module override and rebooted. BOOT and the kernel release were
unchanged. Three injected GPIO short-press off/on cycles produced
successful DECON shadow-latch confirmations for the black frame
and desktop frame. The firmware frame was not selected during
those cycles and there was no new suspend entry or latch timeout.
This test validates the selected scanout buffer. The inherited
DSI timing and panel power remain under the existing handoff.

### VPN2 amplifier lifecycle and #58 SIFS1 replay

Verified the live SM-G955N VPN2 BOOT hash, stock module hashes and
400 kHz amplifier bus configuration before staging the mutually
matched temporary codec and speaker modules. Confirmed both built
module identities were running. The five-second reference WAV hash
matched the previous audible #58 input. ALSA playback and microphone
capture completed, with 384,000 captured stereo frames. The active
amp readback showed blocks 0x90, global 0x80, gain 0x01 and boost
0xf0 before UAIF4 TX and during playback. The I2C submission interval
between the final block control and global enable was 92 microseconds.
No corresponding ordered tone sequence was heard by the microphone.

Booted the known #58 image with the complete VPN2 BOOT saved. Routed
SIFS1 through NSRC0 and SIFM0 to WDMA1 (hw:0,9), with the vendor
capture ASRC enabled. Playback kept UAIF4 on SIFS1. ALSA playback
completed and capture produced 240,640 stereo S16 frames before a
read EIO after the playback clock stopped. The digital capture
contains both expected frequencies and both asymmetric word-marker
segments. It is a software capture across the internal capture
path. It does not establish the waveform outside the SoC.

Aligned the capture to the five-second fixture, adding 261 frames
of leading silence for the capture offset. On VPN2 replayed those
samples via the same temporary amp lifecycle configuration and 64 KiB
buffer with eight 8 KiB periods. Playback and independent microphone
capture completed with 384,000 frames. The measured amplifier readback
matched the first trial and the I2C submission interval was 91
microseconds. The expected ordered acoustic peaks did not return.
Restored the complete VPN2 BOOT and verified the installed codec and
speaker module hashes, the speaker service, the receiver and microphone
PCM mapping, and WirePlumber. The private PCM fixture represents the
DSP plus the vendor capture path and was not committed.

#### MAX98506 feedback from #58 and VPN2

The #58 MAX98506 driver exposes the VMON and IMON ADCs through
the board's ADC Enable control. With the same WAV and playback
buffer, UAIF4 RX through NSRC0 and SIFM0 into WDMA1 captured 288,000
stereo frames with the ADCs off and 288,000 with them on. The first
capture was all zero. With the ADCs on, the amplifier block register
changed from 0x90 to 0x93, the signal peaked at 518 counts, and both
marker frequencies appeared in the expected time windows. A second
ADC-on run with passive register tracing confirmed the result and
peaked at 543 counts. Readbacks during successful capture showed UAIF4
0x01000007/0x0984f000, capture route 0x0000c00c and SPUM
0x00000012/0x00000900. This is a usable positive control for the
amplifier feedback path on this handset, with no gain or calibration
changes.

The first VPN2 diagnostic had a hardcoded 0x90 amplifier check and
therefore stopped the ADC-on trial before playback. The corrected
diagnostic accepted the two observed block enables, 0x90 and 0x93.
Playback completed in both cases. Readbacks matched #58 for UAIF4
control and SPUM, and WDMA1 showed initial progress after it was
enabled, but the ALSA capture returned EIO with zero recorded frames
in both cases. That capture does not resolve whether the amplifier
received the PCM. The VPN2 capture transport needs a positive
control of its own.

Leaving the amplifier ADCs enabled, compared the #58 SPUM ASRC1
setting with ASRC1 bypassed on VPN2. With ASRC1 enabled, the WDMA
pointer initially advanced a few bytes, followed by the same EIO.
Bypassing only ASRC1 (SPUM0 0x12 to 0x02) let WDMA1 and ALSA record
216,000 frames without errors. Every sample was zero, including
snapshots of the coherent DMA buffer throughout the test signal.
This separates the VPN2 capture stall from the lack of the
expected nonzero amplifier feedback. It still does not establish
which side of the UAIF4 link lost the signal.

With SPUM ASRC1 also bypassed on #58, the same signal and
ADC-on fixture produced 288,000 frames with nonzero feedback and a
peak of 940 counts. Bypassing ASRC1 alone therefore does not suppress
valid feedback. During separate active playback, read 36 MAX98506
registers directly from silicon on both kernels, twice per run.
All 36 values matched at both active sample points, including the
I2S format, BCLK source, receive and feedback slots, live status,
boost, blocks 0x93 and global enable 0x80. At idle the vendor format
was 0xc2 rather than 0x42, consistent with a pre-stream format,
and matched once playback was active. The snapshot module only
read registers. Calibration and protection values were untouched.

Isolated UAIF4 BCLK polarity on VPN2 using the documented Samsung
CTRL1 bit 23. The two active format readbacks were 0x0984f000 and
0x0904f000. No other format bit or amplifier setting changed;
ADC monitoring stayed on and capture ASRC1 stayed bypassed.
Each ALSA playback and feedback capture completed with 216,000
captured frames and all-zero samples. Neither sampling polarity
restored the expected voltage/current return. The remaining gap
is between the qualified SIFS1 PCM and the amplifier feedback:
the tests cannot separate the outbound serial data from the
amp's analog stage or the serial feedback return. No permanent
speaker change was applied.

Qualified the VPN2 feedback capture transport with a positive
control in the same boot, keeping UAIF4 TX and RX active, the
amp ADCs enabled, SPUM ASRC1 bypassed and the same WDMA1 buffer.
Changing only NSRC0 from UAIF4 (route 0x0000c00c) to SIFS1
(0x0000c002) changed the capture from 216,000 zero frames to
216,000 frames with the expected tones, peaking at 5,899 counts.
This verifies that the 6.18 diagnostic can record a real signal
from the internal SIFS1 tap under the same stream setup. The
remaining failure is beyond that tap or in the amp feedback
return. It is reproducible without changing the recording API.

#### UAIF4 receiver startup ordering

Samsung's ABOX trigger enables the receiver independently from
the transmitter. The successful #58 monitor run armed capture
before playback, while the initial VPN2 feedback trials enabled
receiver after transmit had already started. On VPN2, held the
reference WAV, period and buffer geometry, amplifier ADCs, and
WDMA1 ASRC bypass fixed. In the control run, UAIF4 CTRL0 became
0x01000005 at transmit start and later 0x01000007 with capture.
In the second run, enabled receive first and observed 0x01000006
before transmit set 0x01000007. Both direct ALSA playbacks and
feedback captures completed, and each 216,000-frame recording
was all zero. This eliminates the late UAIF4 receive-enable bit
alone as the explanation for that missing feedback. It does not
cover starting the entire vendor capture pipeline before playback.

#### Reference UAIF0 format with the microphone idle

The working #58 feedback trace showed UAIF0 CTRL1 at 0x171d75d7,
while VPN2 sets it to 0x0984f000. Earlier clock-divider trials
showed that UAIF0 can pace speaker frames, so repeated the
feedback A/B with the physical microphone stream closed and
switched only the UAIF0 format. Readbacks confirmed each value
during playback. UAIF4 CTRL1 remained 0x0984f000, and the
reference WAV, amp and DMA settings were held constant. Playback
and capture both completed. Each run took 5.51 seconds from ALSA
launch and captured 216,000 zero-valued stereo frames. That
format difference on its own did not restore the reference
feedback. Neither trial changed the installed codec, microphone
or receiver configuration. The temporary modules were removed.

### SM-G955N bottom speaker restored on GPH3

Used the working Samsung #58 boot as the live control and Samsung's
Exynos8895 DT and pinctrl sources as the board reference. A read-only
probe sampled GPH0, GPH1 and GPH3 during the same played fixture.
GPH0-5 through GPH0-7 stayed low. GPH3 was muxed to function 2 on
all four pins. GPH3-0 through GPH3-2 showed clock and data activity in
both runs. GPH3-3 stayed low with the MAX98506 voltage/current ADCs
disabled and transitioned in all nine windows with the ADCs enabled.
WDMA1 captured 288,000 frames in each run, all zero with ADCs off and
with the reference feedback present at a 520-count peak with ADCs on.
This isolates the physical speaker interface to GPH3 even though the
Samsung pinctrl group label calls it the CDMA bus.

Returned to 6.18 VPN2 and confirmed its speaker group selected
GPH0-5 through GPH0-7. Replaced only the speaker DT pin list with
GPH3-0 through GPH3-3, retaining function 2 and the pull-down.
Decompiled and compared both DTBs and verified that the kernel
payload and initramfs matched byte for byte. Preserved and verified
the raw rollback BOOT and protected partitions through TWRP. The
installed MAX98506, ABOX speaker and microphone drivers were the
existing release modules.

The corrected 6.18 BOOT exposed the original three ALSA devices.
Played the same five-second WAV through the normal lower-speaker
playback PCM 0 with no Calliope diagnostic override, and recorded
384,000 frames from the handset microphone on PCM 1. The 523.25 Hz
and 697 Hz tones appeared in order at 197.78 and 467.17 counts in
the strongest 250 ms windows, consistent with the reference and
above the preceding quiet runs. The receiver PCM was not used.

After saving the existing Standard (HiFi) profile in WirePlumber,
selected Bottom Speaker as the default output. The previous active
profile was Voice, which exposes the separate receiver. After a
normal reboot the Bottom Speaker and Microphone were still the
default nodes. PipeWire connected `pw-play` to the default speaker
and `pw-record` to the microphone. The playback exited successfully,
captured 311,296 frames, and reproduced both frequencies in order
with peaks of 192.54 and 458.24 counts. The Receiver PCM and Voice
profile remained available. The patched BOOT was kept installed,
the temporary recovery timer was removed, and `g955n-ubuntu` stayed
as the persistent hostname. There were no error-priority pinctrl,
ABOX or codec messages in that boot's kernel journal. The recorded
audio and vendor artifacts are private and excluded from Git.

### 6.18 hardware inventory and network location

The stock BlueZ Adapter1 service started discovery, reported eight
advertising peers and stopped cleanly. No peer addresses were retained.
The active Wayland GNOME process held both the DECON and Panfrost devices,
and UPower reported the MAX77865 battery. These checks are recorded in
the [mainline hardware inventory](mainline-hardware-integration.md).

A GeoClue client initially returned one 25 km network fix but also caused
the 4.4 GNSS preparation service to fail. After applying the legacy kernel
condition and switching to the mainline network profile, a second request
returned a 25 km network fix with no new legacy GNSS service invocation.
The bottom speaker remained the default PipeWire sink. No satellite fix
was recorded.

### BCM4773 idle SSI clock comparison on 6.18 VPN2

The live SM-G955N used the verified GPH3 speaker BOOT. SPI1.0
was present and unbound. A build against the running release
ran one bounded, read-only SSI comparison. LDO38 moved from
disabled to enabled, the regulator reported 1,800,000 µV, and
it returned to disabled on exit. MCU response was already high
and HOST_REQ stayed low. Requested SPI speeds of 1 MHz and
26 MHz each completed a two-byte read and returned 00/00.
The host driver did not report an effective clock rate. These
results are compatible with an idle or undriven receive line;
they neither qualify a hub response nor identify a bad clock.
No diagnostic module or SPI binding remained. The bottom
speaker was still the default Ubuntu audio sink.

Compared Samsung's `bcm_gps_spi.c`, `bbd.c` and `ssp_bbd.c`.
The vendor worker handles outbound bytes even with HOST_REQ low,
and the ordinary SSP request is sent via the BBD userspace
daemon before a reply is expected. The existing mainline
probe contains only a passive receive qualification path.

### BCM4773 experimental SSI endpoint on 6.18 VPN2

Built the optional SSI transport against the exact running ARM64 release
with kernel build warnings enabled. Verified the GPH3 BOOT and the
unbound SPI1.0 node before loading it from temporary storage. Live open
enabled the hub supply with one regulator user, and a second open
returned EBUSY. Poll reported writable on the idle link. Idle read
returned EAGAIN and a zero-byte write returned zero. Normal close
released the rail. Unbinding with an open descriptor removed the device
node, released the rail, and made the open descriptor report ENODEV
for I/O and POLLERR/POLLHUP. The SPI node was left unbound and the
bottom speaker remained the default audio sink.

No nonempty SSI write or returned frame was exercised. The BBD/RPC
consumer, sensor data and GNSS capability remain unqualified. The
test module was not installed for startup.

### BCM4773 WHOAMI exchange and rev10 power gate

Built and tested a bounded BBD client for the stock, read-only SSP chip-ID
request. Its CRC and framing matched the Samsung FW4773-368 sample.
The mainline SSI write transferred the complete 21-byte request. No
bytes arrived during the four-second response window. Retrying with
the revision 10 power GPIO initially failed before transmission with
EINVAL. Read-only pinctrl sampling showed GPA4-6 in function 2.

Booted a pinctrl-only trial that selects GPIO output for GPA4-6 at
low idle, and retained the GPH3 speaker patch. The transport then
asserted and read back the high level and transferred the same
21-byte request. The result was again zero incoming bytes. This
qualifies the power-gate mux and outbound transport count. The
firmware startup and a valid SSP response remain open. Closing the
probe released LDO38 and unbinding removed the endpoint. Restored
and verified the original GPH3-enabled BOOT.

### BCM4773 firmware startup control and patch reader

Temporarily booted Samsung #58 on the same SM-G955N using a verified
copy of the corrected 6.18 BOOT for rollback. The existing Broadcom
location hub reached ESW:READY, the stock SSP driver read chip ID
0x55 and firmware revision 19032700, and SensorProxy exposed
accelerometer, ambient light and proximity on that kernel.

A bounded startup trace of the owner's original daemon recorded
endpoint names, operation counts and byte counts without retaining
transfer payloads. The daemon opened both power controls, the
BBD control port and ttyBCM before it opened bbd_patch and bbd_sensor.
It read the embedded patch and wrote 513,862 bytes to ttyBCM in
582 calls before and around readiness. The stand-alone patch stream
was 1,023,148 bytes and declared ASIC 0x004774A1. The firmware file
was captured privately from the handset and excluded from Git.

Restored the GPH3 6.18 BOOT. Built the opt-in read-only patch endpoint
against the running kernel and briefly bound it. Missing firmware
returned ENOENT, a same-size modified file returned EBADMSG, and write
open returned EACCES. The original data read back byte for byte and
the endpoint supported seek and EOF. Removed the temporary firmware
file and unbound the driver. The Bottom Speaker stayed the default
output. No firmware was sent to the hub on 6.18 in this test.

### BCM4773 BBD control endpoint on 6.18 VPN2

Built both the canonical module and a renamed live trial with ARM64
`W=1` against the matching VPN2 sources. The trial changed only the SPI
driver and module names so the resident, unbound test driver could stay
loaded. The BOOT hash and Korean board model were checked over USB before
loading.

The real `/dev/bbd_control` node was root-owned with mode 0600. Synthetic
vendor commands exercised unknown, not-ready, ready and crashed status,
including patch transfer flag set, clear and crash reset. Idle reads
returned EOF without readable poll events. An oversize command, embedded
NUL data and a kernel-originated reset command were rejected without
changing status. Unbinding SPI with a descriptor open yielded
`POLLERR|POLLHUP` and `ENODEV` for subsequent I/O. The control and SSI nodes
disappeared and the previously unbound SPI state was restored. PipeWire
retained the default lower speaker sink. No BOOT, firmware or partition
was written and the hub was not powered for this test.

The commands were injected by the test. Actual daemon readiness, patch
transfer, IIO measurements and a receiver fix remain unverified on 6.18.

### BCM4773 queued ttyBCM transport on 6.18 VPN2

ARM64 `W=1` builds passed for the canonical module and a renamed live
variant. Opening the stream on the steady BOOT returned `EINVAL`
because the hub enable pad was still muxed away from GPIO. Repeated the
test on the existing pinctrl-only trial after checking its partition
hash, model, kernel and live DT node. The canonical driver was loaded
from temporary storage. No firmware payload was uploaded.

The root-owned node had mode 0600, reported writable capacity on poll
and returned EOF on an idle read. A single 315-byte write contained
15 read-only, individually framed SSP chip-ID requests. The worker
reported 315 transmitted bytes, zero queued bytes, zero transport
errors and zero received bytes. The byte limit per SSI write was 254.
Exclusive ownership was enforced in both directions between the raw
and queued endpoints. Reopen reset the counters. SPI unbind with a
descriptor open delivered hangup and error on poll, and subsequent
reads and writes returned `ENODEV`. Both nodes disappeared, the 1.8 V
regulator was disabled with zero users and PipeWire still selected the
lower speaker sink.

The successful write qualifies the queued transport and SPI controller
submission. The hub has not provided a chip ID or sensor data on 6.18.

After the trial, TWRP restored and verified the original full VPN2 BOOT
image. Ubuntu restarted with GDM active and the lower speaker selected.
The test nodes and recovery timer were absent. The restore check also
compared all backed-up protected partitions without writing to them.

### BCM4773 legacy power and initial daemon traffic

A new controlled restart on the same handset's #58 logged GNSS enable
off and MCU rail off, followed about 43 ms later by MCU rail on and
then GNSS enable on. The vendor daemon sent `BBD:PassThru=1` before
download and `BBD:PassThru=0` just before `ESW:READY`. The kernel
reported SSP ID 0x55. The #58 trace was restricted to these nodes and
power/control values.

ARM64 `W=1` built the matching 6.18 module. On the existing pinctrl
trial BOOT, the root-only `mcu_power` and `GPS_PWR_EN/value` paths
returned independent state transitions. Invalid values were rejected,
writes with the rail off returned `EHOSTDOWN`, and 315 bytes were sent
with the rail enabled. Unbinding the driver while powered removed
the nodes and disabled the MCU regulator with zero users.

Under a bounded private service, the original on-device daemon ran with
its cache directories on tmpfs and its existing vendor and calibration
mounts read-only. The driver accepted real `BBD:PassThru` messages. One
sync window transferred 536 bytes out and 452 bytes in without an SPI
error. The daemon repeatedly reported `FD:Timeout Sync` before finishing
autobaud. Its status never reached ready, and the driver recorded no
read of the patch binary. The trace used no `bbd_sensor` substitute.
The private firmware file and trial device registrations were removed
after the test.

Separate temporary runs at 1 MHz in mode 3 and at 26 MHz with CPHA
cleared reproduced the timeout and did not reach the patch reader.
The daemon sent BBD-framed sync requests beginning with the escape
marker. Its reads repeatedly began with 0x58 or 0xd8. Offline alignment
checks found three apparent frame delimiters after a one-bit shift,
but zero CRC-valid frames at any tested alignment. The timing trials
were removed. These results point to the receive path and leave the
specific synchronization defect open.

After both trials, TWRP restored and read back steady VPN2 BOOT and
checked the protected partition hashes. The normal Ubuntu boot reached
GDM, the lower speaker was still the PipeWire default, and no legacy
power/TTY/patch endpoints, trial firmware or return timers remained.

### BCM4773 USI8 clock correction and firmware transfer start

Repeated the original daemon trace on #58 with the same device. Its
first 13-byte sync request returned a complete 19-byte BBD frame. A
second request returned 33 bytes before the first firmware read. The
earlier 6.18 captures for the same request had no valid frame CRC.

Instrumented the 6.18 SPI controller only at the sensor hub's platform
address. With the Samsung divisor of two and a request for a 52 MHz source
clock, the clock framework still reported 133.25 MHz. That trial
reproduced the malformed sync replies. Programming the USI8 divider via
its clock provider yielded a 48.45 MHz source with the same divisor,
corresponding to about 24.23 MHz at SPI. Both initial BBD replies matched
the #58 prefixes and lengths. All 24 complete frames parsed from the
bounded syscall sample passed CRC with their original alignment. The
daemon opened the handset's firmware patch and began transfer. Its
progress reset after repeated retransmissions, before `ESW:READY`.
The 83,805 TX bytes in one window include retransmissions.

Larger aligned TX bursts, manual chip select, a different feedback tap,
and a lower requested transfer rate each reached the download phase
without completing it. None of those trial changes was included in the
kernel proposal. Proposal 0140 propagates rate requests through the
USI8 gate and mux and selects the divisor on the hub's board node.
The changed C translation units compiled for ARM64 with `W=1`, and the
edited board DT compiled. The bootable kernel with the integrated
proposal remains untested. The live evidence came from temporary
controller bindings and clock-provider calls.

The original SPI controller binding was restored after each comparison.
TWRP read back the original full VPN2 BOOT, and the handset reached GDM
with the lower speaker still the default PipeWire sink. No trial
firmware, legacy device endpoint or recovery timer remained active.

### BCM4773 firmware completion and chip ID on 6.18

The same-device #58 control run sent 549 reliable frames and received
549 ACKs with no NACK or CRC rejection. With the corrected USI8 clock,
6.18 sent valid frames but initially saw ACKs 0 through 9 followed by
repeated NACK 9. A fixed clock request and periodic GPIO polling did
not complete the firmware transfer. Polling the controller instead of
using its FIFO IRQ, and matching the stock FIFO burst size, also did
not complete the transfer. In one confirmed poll trial, consecutive
physical ACK delivery was about 68–88 ms apart.

The VPN2 kernel runs at 250 Hz with high-resolution timers disabled.
Using a bounded microsecond wait for short PIO transfers reduced the
per-frame delays. The original daemon sent 513,234 bytes and received
ACKs for all 548 reliable frames it sent. The next system call,
opening `/dev/bbd_sensor`, failed with `ENOENT`, and the daemon
reported not ready. The proposed controller fix compiled with ARM64
`W=1` and applied after proposals 0139 and 0140.

A separate live test verified the exact SPI link driver binding and
used the new opt-in probe endpoint. The original daemon opened the
endpoint, sent `BBD:PassThru=0` and reported `ESW:READY`. It consumed
the real 11-byte length-prefixed SSP WHOAMI request. The reply captured
on the SPI stream had a valid CRC and contained the stock chip ID
0x55. The complete trial returned 549 reliable ACKs with zero NACKs
or invalid CRCs. The temporary service remained ready during the
observation window and was stopped after collecting the result.

This validates the firmware bootstrap and identity response. Continuous
SSP sensor streams, IIO publication, a real GNSS fix and booting the
integrated kernel image remain separate validation targets.

TWRP restored and verified the original VPN2 BOOT. The handset reached
GDM with the lower speaker still selected in PipeWire. The return timer,
trial firmware and all four legacy nodes were absent after restart.

### BCM4773 integrated 6.18 boot and daemon autostart

Built the kernel Image and SPI controller module with proposals 0140
and 0141 in an isolated copy of the VPN2 build output. The kernel config
matched the previous VPN2 config byte for byte. Based the embedded DT
on the 0139 pinctrl trial and changed the USI8 compatible and the
mainline hub opt-in boot argument. The loader's embedded initramfs
matched the previous trial byte for byte. Staged matching modules in
the kernel-release updates directory and kept the board firmware file
outside Git.

TWRP verified and read back the new BOOT. Two distinct normal boots
reached GDM and reported the mainline location service running with
zero automatic restarts and `firmware_state=ready patch_transfer=0`.
Each transmitted 513,269 bytes without a pending payload or transport
error at readiness. Between boots, a restart with a temporary strace
override verified a CRC-valid SSP chip ID 0x55. The override and
its private capture were removed before the second boot.

After the second boot, NetworkManager reported connected Wi-Fi,
PipeWire had the lower speaker as its default sink, and the Ubuntu
GNOME Shell process held the DRM display and render nodes. The
daemon's mount namespace showed both the Android system and EFS
mounts as read-only with journal replay disabled. Retained the new
BOOT and enabled service after removing the temporary return timer.
Verified recovery backups and pre-trial launcher copies are available
for rollback. Continuous SSP measurements, GNSS positioning and hub
behavior across system suspend remain unverified.

### 6.18 BCM4773 native accelerometer and Ubuntu SensorProxy

Loaded a renamed, ARM64 `W=1` module on the integrated BOOT and observed
real signed X/Y/Z values. At idle, typical raw axes were approximately
+40, −175, and −3990 counts, giving a norm around 9.56 m/s². Reopening
after an idle interval returned fresh sensor data. The shortened
development restart cycle hit systemd's existing start-rate limit
when restoring the original binding. Reset the failed state and
restored daemon readiness before staging the persistent update.

Built the final module with `W=1`, verified its installed SHA-256,
and rebooted. The service enabled the native accelerometer with zero
automatic restarts. Eight raw-axis triplets had a norm of 9.59–9.61
m/s². Udev selected the stock polling backend and display mount
matrix. The mainline generator masked the 4.4 packed-IIO drop-in,
the active unit ran `/usr/libexec/iio-sensor-proxy`, and D-Bus
returned `HasAccelerometer=true`. `monitor-sensor` confirmed the
accelerometer, with orientation undefined while stationary.
It still reported no light or proximity sensor.

GDM, NetworkManager, Wi-Fi, and the default lower-speaker output were
present after the same boot. The prior module and service were
retained in a private pre-accelerometer backup. Physical rotation
and other sensor measurements remain open.

### 6.18 simultaneous light, proximity and acceleration

The canonical and renamed sensor modules built for ARM64 with `W=1`.
A temporary same-device trial read all three native IIO devices
concurrently. Acceleration still matched the stationary gravity
reading, light reported 7–8 lux, and proximity reported far with
ADC count 232. The far state was the actual firmware detection byte.
The original sensor binding was restored before staging the update.

Rebooted the integrated kernel with the verified updated module. The
original hub daemon was ready with zero automatic restarts. Parallel
IIO reads returned acceleration, illuminance, and proximity. Proximity
continued reporting far with an ADC count of 250. Ubuntu's packaged
SensorProxy reported all three capabilities through D-Bus. Its normal
monitor showed changes to 5 and 6 lux. No physical near-state transition
was induced, and factory calibration coefficients were not written.

The kernel still exposes no backlight class device. GNOME Power Screen
reported brightness -1, so automatic brightness and the hardware
slider are still unavailable. A root-owned ephemeral user dconf
file was returned to the Ubuntu desktop account before rechecking the
setting. The installed GNOME session could then read the enabled
ambient option without the earlier permissions error. The GNOME login
manager, Wi-Fi, and lower-speaker default remained available after boot.

## 2026-11-25 — DSIM0 and S6E3HA6 panel identification

Built the diagnostic against the running ARM64 6.18 VPN2 build with
`W=1`. The SM-G955N guard and integrated BOOT hash matched before
temporary diagnostic insertion. DSIM0 at `0x12870000` reported a
locked PLL, an active PHY, and idle FIFOs. An opt-in three-byte ID read
reached RX completion with BTA timeout (IRQ `0x13140000`).
No ID was accepted from that response.

Historical same-handset boot logs record `lcdtype=13701136`
(`0xd11010`). The Samsung Dream2 panel lookup applies mask
`0xf0ffff` and selects the S6E3HA6 Dream2 A3 SA table. Its brightness
sequence uses calibrated gamma and AOR, temperature and supply
compensation, ACL, and an explicit gamma latch. The integrated
kernel's GNOME, Wi-Fi, sensor daemon, and default lower-speaker
routing were available after the probe. BOOT was not changed.

## 2026-11-25 — Isolate the DSIM bus-turnaround timeout

The loader's timeout register was `0x00ffffff`, identical to the
Samsung driver values of 0xff for BTA and 0xffff for LP receive.
Command packet gating was disabled. Forcing low-power command
transmission alone reproduced the original BTA timeout, and the
escape-mode register was restored.

Extending only BTA to 0xfff returned a DCS long response with ID
`d11010`. The final W=1 build repeated the result on the running
6.18 device and confirmed timeout register restoration to
`0x00ffffff`. Existing display timing and mode were retained.
GDM and the BCM4773 daemon remained active. No calibration or
brightness commands were sent. The native backlight is still absent.

## 2026-11-25 — S6E3HA6 factory brightness resources on 6.18

Built the guarded ARM64 diagnostic with `W=1` and loaded it
temporarily on the integrated SM-G955N boot. After reading live
ID `d11010`, it used Samsung's resource-init key order to obtain
35 MTP bytes at C8, 24 ELVSS bytes at B5, and 33 HBM gamma bytes
at B3 offset two. Every resource was nonblank and matched on a second
read. The DCS global offset returned to zero, the reverse lock
sequence was sent, and the DSIM timeout read back as `0x00ffffff`.

Calibration bytes were cleared from the probe's temporary buffers and
were not logged. No brightness or gamma settings were applied.
Afterward GDM, Wi-Fi and the sensor hub were active, the native DSI
connector was connected, and the PipeWire default sink still pointed
to the bottom speaker. The Linux backlight class remained absent.

## 2026-11-25 — Calculate native OLED gamma from live MTP

Built the DSIM-only and optional AID probes with the running ARM64
6.18 kernel interface and `W=1`. Staged the original Samsung GPL
calculator and Dream2 A3 tuning rows with verified source hashes.
The live AID probe decoded factory MTP and computed 74 gamma rows
for the vendor's 2–420 nit range. Each packed row was nonblank
and the first and last rows differed. The probe sent no gamma
packets. MTP, ELVSS and HBM resource checks, lock-key transmission
and DSIM timeout restoration also completed. GDM and the BCM4773
service remained active. The Linux backlight remains to be wired.

## 2026-11-25 — Verify OLED AOR write, latch and restore

Built the ARM64 AID probe with `W=1` and ran it temporarily on the
integrated 6.18 boot with system suspend inhibited. The live panel
returned AOR `047d` twice. The selected Samsung table entry
`04a3` read back after writing B1 and sending the stock F7 03 latch.
Restoring B1 and sending the same latch returned `047d` again.

The probe sent the lock keys and restored the DSIM timeout.
GDM, Wi-Fi, the sensor hub, the connected DSI connector, and the
default PipeWire bottom-speaker routing were available afterward.
The AOR register change was verified. OLED luminance, the full
brightness packet sequence and Linux backlight binding remain open.

## 2026-11-25 — Dream2 A3 normal-brightness profile readback on 6.18

Built the DSIM and AID variants for ARM64 with `W=1`. The integrated
SM-G955N accepted the complete Samsung normal-brightness sequence at
user level 100, derived from factory MTP and the OEM PAC, gamma,
ELVSS and IRC tables. After the latch, CA, B1, B5, F4, B4, 55, EB
and B8 all matched the expected profile. Reapplying the original
snapshot restored the bytes in all eight registers. The panel lock
keys were sent and the DSIM timeout read back as `0x00ffffff`.
GDM and the BCM4773 daemon remained active. This measured register
state. Physical luminance and the GNU/Linux backlight client path
remain unverified.

## 2026-11-25 — Linux backlight and stock GNOME manual brightness

The existing VPN2 kernel has no built-in backlight class. Built
the matching upstream 6.18 backlight core as a temporary module,
then built the Dream2 A3 driver with its exported symbols and
`W=1`. The live probe registered the raw backlight with range 0–255
and estimated the inherited level as 128 without writing it.
Direct sysfs requests for 100 and 128 matched actual brightness
and all eight verified panel registers.

Temporarily restarted only the user GNOME power service with the
packaged `/usr/libexec/gsd-power` executable and automatic brightness
disabled. GNOME D-Bus reported 50 percent on startup. Requests for
39 and 50 percent produced actual device levels 101 and 129,
respectively. Kernel readback confirmed the expected OLED profiles.
The temporary service override was removed and the previous service
and ambient setting were restored. Wi-Fi, DSI, the sensor hub and
the bottom-speaker routing remained available. Integrated boot,
suspend/resume, automatic brightness response and optical
luminance have not yet been validated.

## 2026-11-25 — Persistent OLED backlight and timed suspend

Installed the matching upstream 6.18 backlight core and Dream2 A3
module in the VPN2 module tree. `depmod` resolved the core dependency
and the systemd unit passed verification. No partitions or BOOT image
were replaced. On a new boot the backlight service was active at
8.1 seconds and GDM at 11.1 seconds. GNOME's installed ambient
controller moved the panel through levels 70, 63, 55, 48, 40 and 35
with ambient enabled. SensorProxy subsequently reported a stable
4 lux. Every step was verified by panel register readback.

An RTC alarm resumed that same boot after 22 seconds of s2idle.
Mutter reported the DSI output enabled. With the ambient control
briefly disabled, wrote level 100 and restored the prior level 42.
Both levels read back from the panel. Restored the user's ambient
setting afterward. NetworkManager reported Wi-Fi connected and USB
SSH was available after resume. An SSH attempt to the previously
recorded Wi-Fi address timed out, so Wi-Fi transport was not proven
by that attempt. Optical output and response to a controlled
external light change were not measured.

The first reboot recreated a root-owned user dconf runtime file
as the administrator ChatGPT process started with the desktop user's
runtime directory. A service drop-in selects the in-memory GSettings
backend for that root process, and the existing temporary file was
returned to Ubuntu ownership. The second reboot kept ChatGPT and
the OLED backlight service active and created the file with owner
`ubuntu:ubuntu` and mode 0600. The current boot had no dconf
permission failures from GNOME. The ambient toggle read enabled and
GNOME reported screen brightness. A separate SSH query to the
current Wi-Fi lease succeeded after this reboot.

## 2026-11-25 — BCM4773 gyroscope, magnetometer, pressure and steps

Cross-checked the Samsung SSP sensor IDs, wire lengths and signed
fields, then built the temporary and canonical modules for ARM64
with `W=1`. Starting the step stream during firmware-ready handling
coincided with two temporary trials losing proximity reports. The
first-read step startup passed simultaneous reads of all seven
IIO devices. The trial then restored the original binding.

Installed the verified module and service with the old files backed
up. After reboot, the daemon reached ready with no automatic restarts.
Gyroscope and magnetometer returned live XYZ samples, with their
physical scales and axis calibration still open. The pressure
reading was approximately 101.60 kPa with the LPS22H scale and
its temperature reading was 37.7 °C. The step endpoint reported
zero on the stationary device. A walking test has not been run.
System SensorProxy continued to recognize accelerometer, ambient
light and proximity. Light resumed reporting lux, and the far
proximity state included a live ADC reading. The OLED backlight,
Wi-Fi and default lower-speaker routing remained available.

## 2026-11-25 — Magnetic heading through stock SensorProxy

The fixed-point calculation passed 11,880 synthetic heading and
tilt cases under the host undefined-behavior sanitizer. Zero,
out-of-range and vertical-axis inputs were rejected. Both the
direct-read and IIO-trigger module variants built with `W=1`.

Staged the exact 6.18 IIO core and trigger modules and the updated
SSI module with the previous module backed up. The integrated
handset rebooted without changing BOOT. It registered the standard
magnetic-tilt heading channel and trigger. The packaged
`/usr/libexec/iio-sensor-proxy` returned HasCompass and delivered
a valid magnetic heading to a seven-second claim by the GeoClue
account. A subsequent native buffer read collected 157 stationary
samples with one distinct value. This checks delivery and range.
Absolute heading and response to physical rotation are unverified.
SensorProxy retained accelerometer, ambient light and proximity,
and Wi-Fi, GDM, OLED backlight and bottom-speaker routing remained
available.

## 2026-11-25 — Revision 10 MAX77865 haptic identification

Samsung Dream2 Korean revision 10 routes PWM channel 1 at 0x104c0000
to gpd0-5 and uses the MAX77865 at I²C address 0x66. Older board
variants use a different controller. The read-only probe built with
`W=1` and returned ID 0x65, revision 0x02, enabled bias and disabled
motor with MCONFIG 0x00, consistent with the same handset's Samsung
kernel log. The probe made no PMIC configuration changes.

The stock-PWM device-tree additions compiled and disassembled with
the expected clock, channel and inherited I²C bus. The FF_RUMBLE
driver compiled as an ARM64 object against the 6.18 interfaces.
The installed kernel still has PWM disabled, so motor motion,
force-feedback playback and suspend cancellation are unverified.

## 2026-11-25 — Real haptic pulses and baseline restoration

A BOOT trial with PWM and FF memless registered the
`SM-G955N Haptics` input device. Three 50-percent FF_RUMBLE
requests ran through evdev. Two elapsed naturally and the middle
request was cancelled explicitly. The handset microphone measured
140–180 Hz amplitude of 8.6–16.6 during the pulses and 0.15–0.20
afterward, with a pre-test noise floor of 0.18. The temporary
recording was removed. GDM and OLED backlight remained active.

The trial kernel did not retain the BCM4773 firmware handshake.
The inner DT comparison showed only haptic additions. The trial
kernel source differed from the known-good integrated clock and
SPI overlay files. Restored the original full BOOT through TWRP,
verified the readback and rebooted. The BCM4773 daemon again
reported ready, and GDM and backlight were active. A corrected
candidate based on the integrated source is required before the
haptic driver can be retained. Suspend cancellation still needs
a handset test.

## 2026-11-25 — Notification LED control block on MAX77865

While the haptic kernel was rebuilding, compared the stock Korean
Dream2 notification LED table with the live MAX77865 registers.
The Samsung RGB driver uses the primary PMIC client at 0x66.
Its red, green and blue outputs are 1, 2 and 3. The read-only
ARM64 probe built with `W=1` and read the mode and three current
registers on the original BOOT; all four returned zero. The probe
did not change LED current or enable states. Actual light output
and Linux LED class registration remain to be verified.

Separately verified that both corrected haptic source files matched
the known-good BCM4773 clock and SPI overlay exactly. The corrected
build config enables only PWM, Samsung PWM and FF memless relative to
the integrated kernel. No corrected BOOT had been installed at the
time of this entry.

## 2026-11-25 — Notification LED class on the original BOOT

Built the LED-only module and the combined PWM-capable modules
for ARM64 with `W=1`. On the verified integrated BOOT, temporarily
bound the LED-only driver to MAX77865 address 0x66. Linux exposed
red, green and blue indicator class devices, with maximum current
codes 82, 7 and 15 from the Samsung normal-mode ratios. Each
channel read back level 3 after a sysfs brightness request and
zero after switching off. Removed the temporary I²C client after
all three outputs returned to off. GNOME, OLED backlight and
the BCM4773 service were still active.

This test verifies LED class and register delivery. Optical output
and combined haptic and LED operation after reboot remain open.


## 2026-11-25 — Integrated haptic and RGB driver on BCM4773 BOOT

Rebuilt the PWM-enabled 6.18 image with the same Exynos8895 clock
and SPI source as the working BCM4773 image. The ready hub registered
an accelerometer, light sensor and proximity sensor with SensorProxy.
GDM and OLED backlight were active, NetworkManager reconnected Wi-Fi,
and PipeWire retained Bottom Speaker as the default sink.

Measured peak accelerometer changes before, during and after vibration
of 11/350/13 counts on scheduled stop and 10/306/9 on cancellation.
A read-only PM notifier then recorded the MAX77865 motor enable bit as
1 at s2idle entry and 0 at resume. The RTC woke the same boot after about
20 seconds. Force feedback worked again with 12/372/12 and 10/334/9 counts
on the corresponding post-resume trials. PWM debugfs state was unavailable.

Verified all three LED brightness requests and exact restoration on the
shared PMIC before and after s2idle. Kept the tested BOOT, disabled the
trial rollback timer, rebooted and confirmed the same BOOT hash, all
three sensor properties, LED registration and readback, GDM, backlight,
Wi-Fi and the default bottom-speaker route. The kernel error-priority
journal was empty at this check. Optical LED output and desktop
notification policy have yet to be tested.


## 2026-11-25 — microSD and NFC supply readback on integrated 6.18

The Samsung Korean revision 10 DT assigns S2MPS17 LDO2 to the
microSD signaling rail and LDO39 to the NFC and heart-rate I²C
supply. The microSD card VCC has a separate 2.8 V GPIO-controlled
load switch. The live DT leaves the microSD controller and
USI10 I²C adapter disabled.

Built proposal 0142 against the active ARM64 kernel configuration
with W=1. Loaded it through an updates module after an ordinary
reboot. The original module is available as fallback and the BOOT
hash is unchanged. The root-only readback returned LDO2=0x28
(2.8 V selector, disabled) and LDO39=0xec (1.8 V selector, enabled).
The pre-existing PMIC report was unchanged. GDM, backlight,
Wi-Fi and the BCM4773 hub were active after the reboot. No supply
voltage or enable was changed by the probe.


## 2026-11-25 — Default-speed microSD candidate

Proposal 0143 adds the Korean board slot to the existing Exynos DW-MMC
controller. It supplies the slot from the GPIO-controlled 2.8 V load
switch and keeps the existing S2MPS17 LDO2 selector. The new ACPM
regulator is optional and validates that selector before exposing its
enable bits. A voltage mismatch leaves the existing codec and hub
supplies available. The trial uses standard SD timing and no UHS modes.

Compiled the ACPM module for ARM64 with W=1. Recompiled the exact live
DTB with the microSD delta and compared the decoded trees. Only the
MMC node, two supplies and their new pin references changed. At this
stage no card I/O or controller registration had been verified.


## 2026-11-25 — MAX77865 wired and wireless input telemetry

The running battery driver reports its charge status as Unknown. A
read-only probe on the same I²C adapter as the fuel gauge read the
charger at 0x69. INT_OK=0xcf showed valid wired input and no wireless
input. DTLS00=0xe0 and DTLS01=0x3b were recorded. Samsung maps charge
state 0xb to discharging even though the cable was detected.

Built the charger-input module for ARM64 with W=1 and temporarily
bound the address. Linux power_supply and Ubuntu UPower independently
reported wired online and wireless offline. Removed the temporary I²C
client and its polling work. No charging configuration was written.
The battery continued to report 99 percent and roughly 4.35 V. Physical
charging, Qi attachment, and the input notification transitions remain
unverified.


## 2026-11-25 — Live microSD host and power sequencing

Installed the MMC candidate with protected partition backups and an
automatic TWRP return timer. On the trial boot, both 2.8 V supplies
registered. An input-only GPIO probe reported card detect asserted.
Temporarily kept the MMC block driver from autoloading while exercising
controller initialization to avoid a desktop mount during diagnosis.

The 11500000.mmc controller registered mmc0, identified IP version
0x270a, and selected internal DMA. It attempted rates from 400 to
100 kHz. Regulator consumers enabled both supplies during scanning.
ACPM readback showed LDO2 move from 0x28 to 0xe8 and back to 0x28 with
its voltage selector intact. No card device appeared in the MMC bus
after separate scans. No block device was created and there was no
filesystem activity. Card detect alone does not establish that media
is installed correctly or responding.

The handset returned from RTC-woken s2idle in the same boot after
approximately 21 seconds. MMC host, GDM, the panel, Wi-Fi, haptics
and the sensor hub remained available. Removed the trial timer and
autoload restrictions and rebooted normally. The MMC host registered
automatically, but no card enumerated. The kernel error-priority journal
was empty at both checks. Keep known-good media identification,
read/write verification and high-speed mode qualification open.


## 2026-11-25 — Persistent charger inputs and NFC/heart-rate I²C bus

Reused the verified microSD kernel image and compared the decoded DTs.
The only functional changes were the MAX77865 charger input node
and the USI10 secondary I²C adapter in I²C1 mode at 100 kHz.
The NFC and optical sensor clients were not probed and no scan ran.

The charger driver loaded from its DT alias and UPower reported USB
online and Qi offline. The new adapter registered on both boots.
The PMIC adapter received a different number. Its fuel gauge,
haptics and three LED devices remained available, and no installed
boot, udev or helper rule was found to depend on the old bus number.

Removed the rollback timer and rebooted. Both devices automatically
registered again. The MMC host, BCM4773 hub, GNOME, panel, Wi-Fi and
default bottom speaker route were still present. The kernel journal
had no error-priority entries at verification. NFC transactions,
optical sensing and charging transitions are still pending.


## 2026-11-25 — S3NRN82 address ACK and CORE_RESET

Built an ARM64 diagnostic with W=1 and verified the only DT change
was an explicit test binding at USI10 I²C address 0x27. The test
powered the NFC controller in normal mode, selected TCXO on the
Exynos8895 CLKOUT1 register and sent CORE_RESET with Keep Configuration.
The first attempt returned ENXIO during the I²C write.

The downstream Samsung driver aliases its firmware-mode WAKE signal
to the firmware strap. Asserted it after VEN and the power-up delay,
keeping it low while VEN was asserted. On two attempts the PMU
readback changed from disabled 0x1 to enabled 0x0, and CORE_RESET
returned a 3-byte payload with status 0 and version 0x10. Each test
powered the device down and restored the masked clock bits.

Restored the previous verified 6.18 BOOT, removed the temporary
diagnostic module and timer, and rechecked UPower, GNOME, Wi-Fi, the
BCM4773 hub, the MMC host and the default bottom-speaker route.
The standard NCI driver is a separate candidate. The discovery
and tag-read paths have yet to be qualified.


## 2026-11-25 — Standard NFC initialization and discovery

Built the native NFC and NCI core modules and the board transport for
ARM64, with W=1 for the board module. Compared the boot DT against the
verified baseline. The only functional DT change was the NFC client on
USI10. The first NFC class boot registered nfc0, but generic netlink
device-up timed out. The kernel logged an I²C receive timeout before
the initialization command completed.

Matched the Samsung transport's receive gate. The IRQ thread now waits
for the first successful transmit before accepting any reads and also
checks the controller's ready GPIO. Kept the same BOOT for the retest.
Generic netlink device-up completed CORE_RESET and CORE_INIT, accepted
a start and stop of discovery, and returned the controller to off.
No physical tag was available for a read test.

An RTC alarm woke the same boot after about 20 seconds of s2idle.
The NFC sequence passed again after resume. NetworkManager reported
Wi-Fi connected, with a single brcmfmac scan suppression logged during
the DHCP coexistence window. GDM, the panel, the sensor hub and the
bottom-speaker output route remained available.

Removed the trial rollback timer and rebooted normally. NFC registered
again and the same commands passed. Verified the MMC host, UPower wired
input, haptic input and RGB LED interfaces. A manual Wi-Fi scan request
was accepted and the device remained connected. The kernel error
journal was empty at the NFC verification following the normal reboot.


## 2026-11-25 — Optical sensor ID and S2DOS03 supplies

The Korean revision 10 Samsung DTS assigns S2DOS03 LDO2 to optical
logic at 1.8 V and LDO4 to the LED driver at 3.3 V. The temporary
DT enabled the second USI5 I²C lane and bound the PMIC and optical
addresses to a diagnostic rather than consumer drivers. The ARM64
module built with W=1.

With no PMIC writes, the S2DOS03 registers reported enable=0x15,
LDO2=1800000 and LDO4=3300000. Both optical rails were off. In a
separate explicit test of the same BOOT, enabled LDO2 only and read
optical chip ID 0x0316. This is in Samsung's ADPD143 ID table. Readback
after the test again showed enable=0x15 and identical selectors.
The LED rail stayed off and no optical sample was requested.
The kernel error journal was empty at the test and GDM, panel and
the BCM4773 service remained active.

Restored the verified NFC-capable BOOT and removed the optical trial
module and recovery timer. Linux IIO exposure and physical sampling
remain pending.


## 2026-11-25 — NFC level IRQ retest and discovery shutdown latency

After restoring the NFC-capable BOOT from the optical readback trial,
generic netlink accepted discovery and returned powered-off. The
kernel nevertheless logged two NCI completion timeouts during the
stop and reset sequence. The NCI core can return success from the
down path after a timeout, so the verifier now also measures elapsed
shutdown time and checks kernel errors.

The replacement module keeps the interrupt masked through power-up and
enables a level-high interrupt after the first successful I²C write.
The interrupt handler checks READY and remasks on a receive error.
This allows the host to receive another queued frame while READY stays
high. Rebuilt with W=1 and replaced only the board NFC module.
The verified BOOT stayed the same.

On the next boot two discovery-stop and power-down trials completed in
13 and 16 ms, with no kernel error entries at the check. An RTC alarm
then woke the same boot after approximately 21 seconds of s2idle.
The NFC sequence passed again, with discovery stop and power-down in
17 ms and no NFC timeout. The resumed kernel again reported a
temporary brcmfmac scan suppression while Wi-Fi was connected.
GDM, the display, the sensor hub and the default bottom-speaker route
were active. Physical tag reads remain unverified.


## 2026-11-25 — ADPD143 standard IIO and active-stream resume

Built the S2DOS03 optical-only regulator and ADPD143 acquisition drivers
with W=1 for the verified 6.18 kernel. DT readback showed the added
USI5 power-provider lane, the two stock optical rail constraints and the
ADPD143 node. NFC pinmux, kernel image and existing display supplies
were preserved. The rail driver validated the programmed LDO2 and LDO4
voltages before registering each supply.

An IIO buffer test received 48 actual FIFO frames. The raw red sums
ranged from 6929 to 6957 and infrared sums from 52351 to 52473. Both
optical supplies were enabled during capture and disabled after the
buffer stopped. No physiological result was generated.

An RTC alarm woke the handset from s2idle about 23 seconds after entry
with the IIO buffer still enabled. The corrected verifier used the IIO
device's realtime timestamp clock and discarded any samples timestamped
before its post-resume check. It read 32 frames before sleep and 32 fresh
frames after resume. Closing the buffer disabled both supplies again.

Removed the trial timer and rebooted normally. The ADPD143 registered
automatically, and the repeated test delivered 48 frames on both
channels, with the supplies returning to off. GDM, the panel, the sensor
hub, NFC and the MMC host remained available. No kernel error-priority
entries appeared at the post-reboot check. Physiological measurement
and calibration remain unverified.


## 2026-11-26 — GeoClue and BCM4773 receiver on Linux 6.18

On the optical/NFC boot, the isolated Samsung GNSS trial started and
stopped successfully and counted 101 checksum-valid NMEA sentences in
35 seconds. Verified read-only EFS and Android system mounts and both
original hub FIFO inodes. The network-isolated GNSS client processes
ran in a private mount clone with a separate temporary cache.

The socket accepted the GeoClue service account. A 55-second socket
client read 65 checksum-valid sentences. The 25-second initial request
had no NMEA and the 55-second run returned a vendor stop result of -1.
For the packaged GeoClue demo, GNOME Location Services was enabled and
GeoClue started the 6.18 receiver relay itself. It received a 25 km
coarse network estimate and the relay recorded 317 valid NMEA sentences
with vendor stop result 0.

After an ordinary reboot the socket, BCM4773 hub, GDM and NetworkManager
were active. The same GeoClue demo acquired a coarse estimate and the
relay counted 281 NMEA sentences, one assistance request and a clean
receiver stop. Neither desktop trial reported satellites or a GNSS fix.
No location coordinates, device-owned vendor files or receiver cache
were added to Git. The release-upgrade flow and outdoor acquisition
remain separate verification tasks.


## 2026-11-26 — S2MPB02 bus bring-up and USI10 coexistence

Samsung's revision 10 Korean Dream2 device tree puts S2MPB02 at address
0x59 on USI10 HSI2C25. Opening the adjacent HSI2C26 bus only received
an address NACK. Merely enabling the HSI2C25 platform child registered
an adapter, but its transfer timed out while the USI remained in
single-channel mode. The Samsung board selects both channels. Using
the Linux USI_MODE_I2C0_1 selection and enabling the HSI2C25 child
at 100 kHz restored bus communication.

The read-only test observed ID 0x00, idle FLED control 0x33 and 0x38,
current byte 0xcc, timeout byte 0x7f, and boost configuration 0x90.
Samsung's probe uses 0x90 to identify revision 1. The diagnostic
released the temporary I2C client and did not enable an emitter or
change regulator state. Module unloading is unavailable on this
kernel. An ordinary reboot removed the diagnostic.

The first chained trial stopped at its partition guard. Backups from
two recovery entries showed an EFS mount count increment and changes
confined to four superblock bytes. The PARAM archive payload was
identical with two trailing bytes changed outside the archive. The
second trial used a fresh verified recovery snapshot for the protected
partition comparisons and retained the original BOOT rollback copy.
Neither protected partition was written by the trial.

With both USI channels enabled, the readback DTB matched the baseline
outside the parent mode, channel status and clock frequency. The
GNOME display manager, Wi-Fi, GeoClue socket and default bottom
speaker route remained available after reboot. NFC initialization,
discovery and shutdown passed, and optical acquisition yielded
48 frames before returning both supplies to off. No priority-error
kernel entries were present at the end of those checks. Camera
streaming, flash emission and iris support remain unverified.


## 2026-11-26 — White torch LED class and s2idle

Added one I²C node to the verified dual-channel USI10 board and compiled
the S2MPB02 LED driver against the installed Linux 6.18 release with W=1.
The GPIO mapping and 60 mA upper limit follow Samsung's regular
flashlight path. The unused flash trigger stays low. The driver checks
the boost configuration before claiming the output and touches only the
first channel's mode and torch-current fields.

The module loaded automatically. After rebooting into the build with
hardware-backed brightness readback, four off-to-60 mA cycles read back
the GPIO and current selector and ended with the GPIO off. With torch
level 1 and the optical buffer active, the phone completed RTC-woken
s2idle on the same boot. The torch read back level 1 after resume and
level 0 on shutdown of the test. Optical IIO produced 32 fresh frames
after wake and both optical supplies returned to off.

USB and Wi-Fi management paths, GDM, the GNSS socket and default bottom
speaker route remained available. The Wi-Fi driver logged one scan
suppression status 4 after resume. In brcmfmac this bit denotes temporary
scan suppression around a DHCP critical-protocol interval. A subsequent
NetworkManager rescan succeeded without another kernel error, with the
link connected. Removed the BOOT trial timer and kept the tested image.
The observations verify the GPIO and current programming. Visible
emission and the camera flash strobe require separate tests.


## 2026-11-26 — Camera ROM modules and the two 1.8 V supplies

The Samsung Korean board source allows two alternatives at each camera
position. The stock driver classifies front EEPROM data on HSI2C28 at
0x51, offset 0x30, and rear SPI ROM data on camera SPI0, offset 0x40.
S2MPB02 LDO6 and LDO17 read 0x30 with both supplies off, matching
the 1.8 V selectors in the Samsung regulator description.

The 6.18 ROM driver uses a bounded five-byte read on each bus. Rear
SPI uses the Samsung read opcode, a 24-bit address and an active-low
chip select. The device attribute exposes a model name and requires
root. Each successful and unsuccessful transaction has a matching
regulator-disable path. No camera image, calibration dump, or module
serial is recorded. The torch and its existing GPIO path share the
same S2MPB02 I²C client as the two new regulators.

The handset returned S5K3H1 for the front and S5K2L2 for the rear on
three reads apiece. Both 1.8 V supplies returned to off. The normal
reboot preserved the results and showed mode 0400 for the two model
attributes. RTC-woken s2idle preserved the boot ID and both model
reads passed again. The verified DT fragment rebuild matched the
DTB used in the trial byte for byte. Both modules built with W=1.

The same boot passed NFC initialization, RF discovery and shutdown,
and returned 48 optical FIFO frames with both supplies disabled at
the end. USB and Wi-Fi responded, GDM remained active, and PipeWire
still listed the bottom speaker as its default. One existing temporary
brcmfmac scan suppression occurred after resume. Camera sensor clocks,
CSI streaming, V4L2 capture and iris support have yet to be verified.


## 2026-11-26 — Front sensor control at 26 MHz

On the handset, the unused S2MPB02 LDO5, LDO13 and LDO16 selectors
read 0x24, 0x58 and 0x58 while disabled. The stock standalone S5K3H1
power sequence uses these rails at 1.05, 2.8 and 2.8 V together with
the shared 1.8 V I/O rail. The new provider checks the selectors
and only registers rails present in the board description.

USI11 switched to dual-channel I²C mode to preserve the established
front EEPROM bus and enable the sensor bus at address 0x35. The
sensor driver follows the stock reset and clock pin order. With
26 MHz reported by the clock framework, it read sensor ID 0x3081
and revision 0xa3 three times. Each read verified standby, then idled
the clock pin, asserted reset and released all four regulators.

The stock Set A 1632×918 at 30 fps table has 83 16-bit writes. The
matching width and height values were checked against the source.
Three consecutive bounded tests on the handset saw the hardware
counter advance from 1 to 4. Each test stopped the stream, observed
the counter return to 0xff with mode 0, then verified all four
regulators off. The same test passed before and after RTC-woken
s2idle on the same boot. The front and rear ROMs remained accessible.

The updated modules built with W=1. The tracked DT fragment built to
the same DTB as the verified trial. Removed the trial timer and kept
the tested image after a normal reboot. NFC initialization, discovery
and shutdown, 48-frame optical capture, GDM, USB and Wi-Fi connectivity
and the default bottom speaker route remained available. One
brcmfmac temporary scan suppression was logged after resume. The
front test observes the sensor frame counter. CSI reception, pixel
capture and Ubuntu camera app operation have yet to be verified.


## 2026-11-26 — Front CSI reception and camera clock

On the working 6.18 boot the Exynos8895 CAM power status low field was
0xf and the clock controller reported CSIS1 bus gates already enabled.
The CSIS1 mapping at 0x12cb0000 returned version 0x03070000. The link
test used two D-PHY lanes, virtual channel zero, RAW10, settle code 7
and the handset's previously verified 1632×918 S5K3H1 sensor mode.

At the 33.3125 MHz boot camera clock, CSIS1 observed frame start and
end and the frame counter advanced by two. The receive overflow bit
was set. With the other settings fixed and the camera bus at
133.25 MHz, three consecutive tests saw two frames and both events
without receiver errors. The same check passed after a normal reboot.
The probe verified DMA inactive on all four virtual channels, restored
the shared PHY and receiver settings and verified that the camera
clock returned to its original rate. The front sensor's four rails
returned to off.

The normal CAM0 System MMU reported version 0x70000011. A separate
bring-up read incorrectly accessed optional capability register
0x874 and generated a synchronous external abort. The faulting
instruction was resolved against the exact test module. Rebooted the
unchanged BOOT and checked GDM, Wi-Fi, the location hub and the
default bottom speaker. The corrected read of capability0 alone
returned 0x2080331c, which clears the optional second-register flag.
The subsequent CSI reception check passed. The exploratory
capability reader is separate from the checked-in link probe.

The separate 6.18 V4L2 build produced the ARM64 Image and media
controller, videodev, async and fwnode modules. The handset tests
above used the existing kernel. System MMU mapping, DMA transfer
and app capture are separate validation steps.


## 2026-11-26 — CAM0 translated buffer lifecycle

Connected the CSIS1 diagnostic consumer to the stock board's CAM0
mapping at 0x12d10000 with the camera bus clock parent and gate. The
tracked fragment compiled to the flashed trial DTB. Both diagnostic
modules built with W=1. CAM0 and ABOX used separate IOMMU groups.

The first test found that the diagnostic's 32-bit range check rejected
an otherwise valid allocation ending at 0xffffffff. After correcting
the inclusive end check, an ordinary boot and a driver rebind each
mapped all 1024 pages of a 4 MiB buffer at the expected physical
addresses and verified that the mappings were removed. The same
mapping test passed after suspend and resume.

A bounded RTC-woken s2idle cycle completed on the same boot. Both
camera module ROMs remained readable, the front sensor chip ID matched
and its frame counter advanced before and after resume, and all four
front sensor rails returned to off. GDM and GeoClue were active, Wi-Fi
reconnected and accepted a new scan after one temporary scan suppression
message, and PipeWire retained the bottom speaker as the default route.
The trial return timer was removed after verification. This trial
enabled no CSI DMA engine and captured no pixels.


## 2026-11-26 — CSI link resource split and DMA common access trial

The original CSIS1 link probe requested the entire 16 KiB CAM CMU
resource, overlapping the 4-byte gate owned by the now-bound CAM0
provider. The probe now claims the four individual registers it reads.
The revised module built against the running ARM64 kernel with W=1.

A separate, temporary read-only trial added CSISx4 common-register
access to the link probe. Its SSH connection stopped responding before
it returned any register values. Fresh USB-network and Tailscale
connections failed. The Mac still enumerated the USB serial function,
but no console response was received. No DMA enable, kernel install
or BOOT flash was requested by this trial. The exact failing access
and state of the device could not be recovered from the host. The
experimental common MMIO reads were removed from the revised probe.
A handset reboot and prior-boot log check are pending, as is the
on-device regression for the narrowed CSI link probe.


## 2026-11-26 — V4L2 front sensor build and board endpoint

Built the updated front sensor module with W=1 against both the
running-kernel configuration and the separate 6.18 media build.
Checked that the former contains no V4L2/media framework references
and the latter uses the media entity, subdevice and fwnode interfaces.
Recompiled and decoded the board DTB to confirm D-PHY bus type,
clock lane zero and data lanes one and two, with CAM0 still present.

The handset was unreachable over USB network and Tailscale after the
earlier common-register trial. No image, module or device-tree change
was deployed in this step. Runtime registration, receiver binding,
DMA pixel transfer, camera apps and suspend with the camera in use
remain unverified.


## 2026-11-26 — CSISx4 DMA clock prerequisites

Samsung's Exynos8895 sensor clock setup requests both DMA and QoS
virtual clocks. The CAL tables map their Q-channels to CAM CMU
offsets 0x3028 and 0x3038. The CAL gate read uses bit 21 when bit 20
selects manual control, and the inverse of bit 28 in automatic mode.
The earlier common-block trial checked bit 21 alone and did not
read either Q-channel. Those checks could not establish the clocks
or explain the interrupted transport.

The revised one-shot clock snapshot checks CAM power and reads the
separate CAM CMU registers only. An ARM64 W=1 build succeeded and
the module metadata exposes the new parameter for the installed
kernel release. USB network and Tailscale still did not respond.
The clock snapshot has not run on the handset.


## 2026-11-26 — CS47L93 wired jack integration build

Compared the Korean dream2lte codec child to Samsung's Madera switch
driver. It uses clamp mode 0x8 with JD2 enabled, the clamp rise and
fall IRQs and active-low insertion polarity. The stock analog
headphone pins are HPOUT2L and HPOUT2R, and headset capture is
wired to IN1BL with MICBIAS2A.

Built the receiver audio module for the current release with W=1.
The build applies the jack hook to the capture-codec link after its
existing initialization and calls the helper before link removal.
Verified the module references the standard ALSA jack API. Compiled
and decoded the board DT fragment and confirmed the only audio-node
change was the optional detector property. The handset was still
unreachable. No hardware registers, audio module or BOOT partition
were changed. Actual insertion events, audio playback and capture,
and preservation of acoustic bottom-speaker playback on the trial
remain to be checked on the handset.


## 2026-11-26 — Wired headphones UCM validation

Samsung's mixer configuration routes AIF1RX1 and AIF1RX2 to the
stereo HPOUT2 outputs. Mainline CS47L92/93 provides the matching
mixer controls and a hardware short-circuit protection control.
The UCM sequence mutes first, enables protection, sets both levels
to -28 dB, wires the input mixers, and then unmutes. Disconnecting
the UCM route mutes it before removing the sources.

Ran unchanged profile files against Ubuntu's libasound 1.2.11 with
a simulated ALSA control device, both with and without the CARD
Headphone Jack control. Without it, the only HiFi devices were the
bottom speaker and built-in microphone. With it, UCM resolved
Headphones to PCM 2, used the correct jack control, issued all
expected HPOUT2 writes in order and rejected conflicting playback
selections in both orders. The built-in microphone could be
selected alongside Headphones and remained selected when returning
to Speaker. USB Ethernet and Tailscale remained unavailable, so
hardware sound, jack-state changes and GNOME routing are unverified.


## 2026-11-26 — Camera PMIC reset state and optical bus supply

After the handset connection returned, the unchanged CAM0 BOOT
showed the S2MPB02 probe rejecting the front digital supply. A
read-only I2C module reported the disabled LDO5, LDO13 and LDO17
selectors as 0x30, 0x5c and 0x5e. Samsung's camera rail specifications
and the previous working camera trial use 0x24, 0x58 and 0x30.
The other two front selectors already matched.

The revised regulator module built for the running release with W=1.
Verified the previous module hash against the retained original,
installed and read back the candidate, and rebooted normally without
changing BOOT. The new driver confirmed all three selector changes
with the enable bits clear. The torch LED class returned at brightness
zero, CAM0 completed its DMA mapping test, and the default bottom
speaker route was present. The next front sensor chip read returned
ENXIO and its four rails returned to disabled. USB and Tailscale
then stopped responding. The separate CAM clock snapshot did not
return. No successful camera capture is claimed and the newest
transport failure has no confirmed cause.

The optical driver's ID read still timed out. A separate ACPM read
showed S2MPS17 LDO39=0x2c, with the enable mode cleared. In the
previous working optical and NFC checks it was 0xec. The Samsung
revision 10 optical node and NFC node both reference VDD_NFC_1P8,
provided by LDO39. The current Linux optical node lacks a consumer
reference for that rail. This is a concrete missing dependency;
the optical transport needs to be retested after adding it.


## 2026-11-26 — NFC and optical LDO39 integration build

The previous handset startup reported LDO39=0x2c when the optical
I²C transfer timed out. Working NFC and optical checks had shown
0xec. The stock Korean revision 10 DTS identifies this regulator
as VDD_NFC_1P8 for both devices. The new ACPM descriptor checks
selector 0x2c and reuses the existing masked regulator enable
path, preserving the voltage bits.

Built the ACPM provider, NFC NCI and reset modules, and ADPD143
against the handset release with W=1. Compiled and decoded a DTB
from the installed board description and the three tracked
fragments. Both vddio-supply properties resolve to the same LDO39
phandle with 1.8 V minimum and maximum constraints and no force-on
property. The handset did not respond over USB network or Tailscale,
so nothing was installed. Live LDO39 state, concurrent NFC and
optical operation, and boot and suspend regressions remain pending.


## 2026-11-26 — Validate ramoops console and camera trace build

The last available previous-boot journal ended before the camera
test. The installed DT has an ordinary crash record and recovery
pmsg, with zero space for the live printk console. The updated
DT splits the 16 KiB crash area into an 8 KiB crash record and
an 8 KiB console ring. Linux 6.18 allocates those two sections
before pmsg. Confirmed from a decoded board DTB that the overall
32 KiB reservation and 16 KiB pmsg location at 0x92004000 are
unchanged. The known-good config already has PSTORE_CONSOLE and
PSTORE_PMSG.

Built the optional front sensor trace into the module in both the
running configuration and the media-enabled build with W=1, and
verified the parameter in each module. The trace identifies the
rail, clock, reset, chip ID request and power-off phases. USB
network and Tailscale remained unavailable. No BOOT change or
warm-reset console recovery was attempted.


## 2026-11-26 — Wired headset microphone detector build

The stock Korean board uses MICDET1 source 0, ground selector 1
and MICBIAS2A. Its ADC table maps code 63 to 1257 ohms and code
64 to 30 kilohms. The trial accepts code 64 as a microphone candidate
and leaves over-range values unclassified. It starts detection only
after a stable insertion, cancels after one second, and restores the
detector, bias and clamp fields after the measurement. The headphone
jack and microphone jack report independently.

Built the receiver audio module with W=1 and confirmed its MICDET1
handler and DAPM bias references in the linked module. Compiled and
decoded the paired optional DT fragments and verified both properties
on the existing audio node. USB and Tailscale remained unavailable.
No trial was deployed, and microphone classification, GNOME capture
routing and acoustic recording have yet to be verified.


## 2026-11-26 — Live shared LDO39 and ramoops console qualification

The sensor traces after the owner's reboot showed all four power
requests, clock enable, reset release and MCLK pin selection
make it to the chip-ID transfer. HSI2C returned ENXIO and sensor
power-off completed successfully. The front EEPROM and rear SPI
ROM separately identified S5K3H1 and S5K2L2. A bounded read-only
Top CMU probe observed CIS_CLK1 mux and divider zero and its gate
transition 0x00100000 to 0x00300000 and back during the failed ID
read. The remaining cold sensor communication failure precedes
CSI frame reception. The gate result is a register observation
without a measured waveform at the sensor pin.

Built the combined board image with the same 6.18 Linux Image and
initramfs, the LDO39 and console DT settings, and the three updated
ACPM, NFC and optical modules. Verified retained copies of the old
modules, made fresh recovery backups, and read back the BOOT-only
write. Confirmed NFC DEV_UP, CORE_RESET, CORE_INIT, RF discovery
and DEV_DOWN on the handset. NFC alone toggled LDO39 from 0x2c to
0xec and back. During simultaneous optical acquisition NFC released
its reference while LDO39 stayed enabled and 64 valid red/infrared
FIFO frames were read. LDO39 returned to 0x2c when capture ended.
The same sequence passed after an ordinary reboot and after an
RTC-woken s2idle cycle on the same boot.

The first console marker was below the boot console log threshold.
The next test temporarily raised the console level and recovered
the marker after reboot from console-ramoops-0 via USB serial.
The separate pmsg record still contained the loader stages through
LINUX. Both USB-network and Tailscale SSH returned, though their
availability lagged behind the USB serial login after reboot.
Removed the trial return timer and retained the tested image.
GDM and the location hub were active, network connectivity returned
after s2idle and the built-in bottom speaker stayed the default route.
A temporary brcmfmac scan suppression was logged on resume.
Physical NFC tag reading and optical signal interpretation remain
unverified; this test did not use a physical tag or derive heart rate.


## 2026-11-26 — Front camera sensor, pin states and CSI link after reboot

On the combined board image, S5K3H1 responded with chip ID 0x3081
and revision 0xa3. Samsung's optional 3H1-C3 path enables LDO7
for I²C pull-ups. A temporary comparison confirmed the chip ID
before, during and after enabling that rail, both on the boot
following the earlier s2idle cycle and after a separate normal
reboot. The rail was enabled from 0x30 to 0xb0 and restored to
0x30 in each comparison. These tests do not establish the cause
of the earlier ENXIO or characterize a fully cold power cycle.

A bounded pin read found the reset GPIO low with MCLK mux
function 0 before and after the sensor check. During the active
read it found reset high and MCLK mux function 2. Both I²C pins
retained function 2. With CAM0 bound, the revised CSI link probe
received two frames with start and end events, no receiver errors,
and PHY status 0x000000f0. It restored the CAM bus clock to
33.3125 MHz. GDM and the location hub were active, Wi-Fi was
connected, and the bottom speaker was still the default sink.
The CSI test observes frame boundaries. DMA pixel transfer and
camera apps remain unverified.


## 2026-11-26 — Review of incorrect automatic display rotation

The owner reported that, with the screen facing them, the clock appeared
on the left for both side-facing camera positions and on the right for
both vertical camera positions. This is a physical observation of the
lock screen. It does not establish a fixed 90-degree sensor correction.

The running 6.18 handset used the packaged iio-sensor-proxy polling
backend with the display mount matrix `-1,0,0;0,-1,0;0,0,1`.
GNOME reported PanelOrientationManaged=true with orientation lock off.
One passive sample series captured a transition from SensorProxy
`normal` to `right-up` and Mutter transform 0 to 3 (270 degrees).
A separate spot check paired `left-up` with transform 1 (90 degrees).
Neither check independently labeled the physical handset pose or
observed the rendered lock-screen pixels at the panel.

The same boot logged Mesa scanout-resource creation failures and
DECON SWIOTLB mapping failures, with only about 3 MiB of aggregate CMA
free in a later snapshot. These are display-path errors. There is no
event-level evidence yet tying them to the physical rotation symptom
or proving that CMA pressure is the cause. The sensor matrix, GNOME
settings and installed kernel were left unchanged.


## 2026-11-26 — DECON allocation under native GNOME Wayland

On the running 96 MiB display pool, a non-modesetting DRM test
allocated a 720×1480 dumb buffer and imported it into the Panfrost
render node. The same code returned ENOMEM from CREATE_DUMB for
1440×2960 and 2960×1440. Ordinary Panfrost shmem allocations exported
as DMA-BUF but could not be imported into DECON.

Applied proposal 0146 to a copy of the reviewed board tree. The
packed trial changed exactly one embedded DTB size cell plus the
boot-header image ID. The kernel payload, initramfs, outer Samsung
DT and load addresses were verified against the running reference.
Made a fresh private recovery backup, flashed BOOT only, and
verified readback and protected partition digests.

The 160 MiB display pool booted on the same kernel release. The
DRM test allocated and shared both panel-sized geometries. Mesa
GBM allocated three concurrent linear scanout buffers in each
geometry. An additional EGL test identified Panfrost/Mali-G71 and
rendered into three DECON GBM buffers without changing the panel
mode. This passed three runs after an earlier ENOMEM in that test.

GNOME held the DECON card and Panfrost render node, and still
managed orientation. USB SSH returned, Wi-Fi was connected, the
location hub was active and PipeWire kept the built-in bottom
speaker as the default output. Retained the BOOT and removed the
trial return timer. The speaker route was checked without replay.

Over the first 203 seconds, the journal still had 51 GNOME Mesa
scanout-resource messages and six DECON SWIOTLB failures. The
preceding boot had 1227 Mesa messages and ten DECON failures in
a longer observation with different workloads. The counts do not
quantify the improvement under a controlled workload. General
Panfrost shmem imports still failed. The enlarged pool improves
allocation headroom. It does not establish elimination of graphics
errors, a DRM presentation timing improvement or correct physical
rotation in all four positions.

Samsung's Exynos8895 DTS describes the active G0 IDMA register
bank as a client of DPU1 SysMMU at 0x12910000. The current DECON
handoff binds the G0 bank, keeps the boot framebuffer available
and has no translated DPU1 domain. A future domain handoff needs
to preserve that framebuffer while changing scanout translations.


## 2026-11-26 — Correct the native BCM4773 display axes

With the camera at the top and USB port at the bottom, the owner saw the
lock-screen clock on the right. The same pose produced approximately
+4100 raw X counts, a much smaller Y reading, SensorProxy right-up and
Mutter transform 3. Under the intermediate matrix `0,1,0;-1,0,0;0,0,1`
the same pose reported normal and Mutter transform 0. The owner
confirmed the clock moved to the top.

A second physical sequence showed that with the camera to the right,
the main raw axis was negative Y, while with the camera to the left,
it was positive Y. The intermediate matrix classified those as
right-up and left-up respectively, reversing the physically upper
edge in both landscape poses. The owner reported an inverted image
in both landscape poses and when the camera faced down. The latter
reported bottom-up and transform 2 even with the intermediate rule.

Set the native accelerometer's udev mount matrix to
`0,-1,0;-1,0,0;0,0,-1`. This maps camera-up to the negative Y
expected by SensorProxy and camera-right to positive X, and preserves
the handedness of the axes. The rule scopes the correction to
`g955n-bcm4773-accel`; the existing 4.4 packed sensor rules are separate.

Verified the rule with udevadm, backed up each previous revision,
triggered a change for that IIO device alone and restarted the packaged
SensorProxy service. SensorProxy still exposed acceleration and ambient
light. The scanout allocation and rendering path was not changed.

The final physical sequence, camera up, right, down and left, produced
SensorProxy normal, left-up, bottom-up and right-up. Mutter reported
transforms 0, 1, 2 and 3 in the same order. The owner reported normal
display orientation after the sequence. GNOME, Wi-Fi and the location
hub stayed active and the bottom speaker remained the default sink.
The udev file is installed persistently. No reboot or rotated touch
target test was performed for this rule change.


## 2026-11-26 — Live DECON reserve and DPU1 System MMU check

With the 160 MiB display pool and GNOME still running after the
physical rotation tests, aggregate CmaFree was approximately
12.6 MiB. A fresh, sequential KMS allocation and PRIME import
into Panfrost succeeded for both 16.3 MiB panel-sized geometries.
CmaFree counts currently unused CMA pages across pools. The DT
pool is reusable, so this value is not the largest reclaimable
allocation or the amount of memory used by DECON. This supports
keeping the current allocator headroom. It does not quantify a
minimum reliable pool size.

A read-only ARM64 probe on the existing boot found DPU0 status
0x3000f, DPU1 ACLK and nonsecure PCLK both 0x00200000 and the DPU1
Q-channel at 0x003f0003. The Samsung CAL tables describe the two
clock locations and the Q-channel. With the same clocks available,
an isolated one-shot read of the stock nonsecure DPU1 register
range returned version 0x70000011 and control 0x00000004.
Mainline CTRL_ENABLE is 0x5. No DPU1 translation or register
changes were requested by the probes.

The underlying 6.18 Exynos driver delegates reserved-region
processing to the DMA IOMMU helper. Its DT parser supports an
identity-mapped firmware framebuffer through a memory-region
and matching iommu-addresses entry. The IOMMU core installs direct
mappings before attaching the device to its DMA domain. The DECON
handoff will also need to keep the SysMMU runtime-active while
scanout is active before a DMA-domain test is safe. No domain
was attached and no framebuffer was presented through DPU1.

The read-only clock snapshot module stays inert until the next
ordinary reboot because the running build has module unloading
disabled. Its temporary file was removed. The second probe
exited from initialization after logging its result and did not
leave a resident module. GDM and the existing scanout stayed active.


## 2026-11-26 — DPU1 translated scanout build

The existing handset boot returned DPU1 System MMU version
0x70000011, control 0x00000004 and CAPA0 0x20813103. Bit 11 is clear,
so the Linux 6.18 probe should skip the optional CAPA1 register.
The isolated read completed without enabling translation.

Built the DPU1 clock provider and patched DECON handoff for the
running ARM64 kernel with W=1. Proposal 0147 applied with zero fuzz
to the exact DECON source used to build the module. Compiled the
board fragment on top of the retained DT and decoded it again.
The resulting phandles connect G0 to DPU1, DPU1 to its inherited
display clock provider, and the page-aligned firmware framebuffer
to its identity IOVA from 0xcc000000 through 0xcd042fff.

The translated branch checks every framebuffer page before holding
the IOMMU supplier active. The normal untranslated CMA branch is
still selected without the opt-in fragment. Before system sleep
the translated branch latches the firmware buffer while the DMA
device is still usable. It keeps the original framebuffer referenced
and restores the prior scanout after the System MMU resumes.

The candidate modules and DT were not installed. Direct PRIME
import of noncontiguous Panfrost buffers, G0 latch, restored
scanout after suspend and the effect on CMA requirements remain
unverified on hardware.


## 2026-11-26 — Live DPU1 PRIME scanout and resume

Built the DPU1 trial using the previous Linux Image, initramfs and
outer Samsung DT. Verified the new embedded board DT and both module
hashes, retained the original DECON module and made a fresh private
recovery backup. The BOOT-only write was verified with protected
partitions unchanged.

After boot, the clock provider, native Exynos System MMU and DECON
all bound. The DPU1 supplier and DECON consumer were runtime-active,
and the DMA group reported the direct reservation from 0xcc000000
through 0xcd042fff. A KMS-to-Panfrost import and the formerly failing
Panfrost-to-KMS import both succeeded at 1440×2960 and 2960×1440.

A bounded DRM fixture rendered three linear buffers on Mali-G71 from
the Panfrost DRM render node and imported them through PRIME. The
fixture completed twelve presentations on DECON and the kernel
reported twelve desktop-buffer address latches. The user Wayland
session was kept alive and its virtual console restored afterwards.
A same-boot RTC-woken s2idle cycle succeeded. The fixture completed
another twelve presentations after resume, with 24 verified address
latches across the two runs and zero DPU1 fault, DECON latch timeout,
SWIOTLB allocation or GNOME Mesa scanout-resource messages in the
scoped journal checks.

GDM, USB SSH, the location hub and Wi-Fi were present after resume.
PipeWire kept the built-in bottom speaker as default; this trial did
not replay an acoustic reference. The persisted mainline rotation
rule retained its verified matrix. The trial return timer was removed
after the checks. The translated device uses the firmware framebuffer
reservation rather than the DECON-only CMA pool. A separate comparison
BOOT was built with the now-unreferenced pool removed.


## 2026-11-26 — Live DPU1 scanout without the DECON CMA pool

Booted the same Linux Image, initramfs and two display modules with
the unused DECON CMA node removed. The fresh recovery backup and
BOOT readback matched, and protected partitions were verified.
The tracked DT fragment reproduces the trial description with
equivalent phandle references. The handset reports CmaTotal of
32768 KiB, down from 196608 KiB when the 160 MiB display pool was
present. The firmware framebuffer identity reservation remains.

Full-size PRIME sharing passed in both directions at 1440×2960 and
2960×1440. Panfrost rendered into buffers imported by DECON and the
KMS fixture verified twelve presentations and twelve scanout latches
before and after one same-boot RTC-woken s2idle cycle. There were no
DPU1 faults, DECON latch timeouts, SWIOTLB allocation errors or
GNOME Mesa scanout-resource errors in the scoped journal checks.

The normal Wayland virtual console was restored. GDM, the location
hub, USB SSH and Wi-Fi were present after resume, and the built-in
bottom speaker remained the default PipeWire sink. The test did
not replay audio or repeat physical rotation and touch. The 32 MiB
global CMA and the previously verified sensor rule were left in
place. Removed the trial return timer and retained the tested BOOT.


## 2026-11-26 — Camera clock snapshots and handset recovery

On the retained DPU1 boot, USB-network SSH, Tailscale and the serial
console stopped responding while the idle CAM CMU snapshot ran.
After a normal restart the handset returned. A second snapshot
limited to the three CSIS1 gates also interrupted response. This
second test still ran before acquiring the camera bus clock.
The archived synchronous abort belongs to the older optional CAM0
capability read. No new record in pstore or the previous journal
identified a failing instruction in either clock snapshot.

The previously successful link test reads those three gates after
enabling the camera bus at 133.25 MHz. Changed the source to use
that same clock ownership and rate window for snapshots. The link
snapshot reads only its three gates. An additional CAM CMU read
requires one individually allowlisted offset, with markers before
and after the read. ARM64 W=1 build passed. The changed diagnostics
were not run on the handset after the second restart.

After the second restart, the retained BOOT checksum, absence of
the DECON-only CMA pool, active DPU1 domain and both directions of
full-size PRIME sharing were verified again. GDM, USB SSH, the
location hub and Wi-Fi returned. PipeWire reported the built-in
bottom speaker as default. The diagnostic never enabled camera DMA
or wrote BOOT, and camera pixel capture remains unverified.


## 2026-11-26 — Fingerprint, Bluetooth and charger checks

The Korean revision 10 stock DT and Samsung source identify the
fingerprint controller as NAMSAN VFS8xxx on USI0 SPI at 0x10440000,
with DRDY on GPA1-3, enable on GPJ1-6 and chip select on GPD1-2.
The stock DT marks the controller secure-mode. The released kernel
source includes a nonsecure driver path, while the matching source
defconfig enables Trustonic and has fingerprint secure compilation
disabled. Those sources do not establish access policy in the
installed firmware. Current mainline leaves USI0 and its SPI child
disabled, exposes no fingerprint device, and has no fprintd package.
The upstream libfprint supported device list has no NAMSAN SPI entry.
No peripheral transaction, enrollment or authentication was attempted.
[libfprint supported devices](https://fprint.freedesktop.org/supported-devices.html)

On the active translated-DECON boot, BlueZ accepted an eight-second
LE discovery request and delivered 21 distinct live advertising
reports. It also accepted and stopped an eight-second BR/EDR
discovery, which produced no live peer report. The adapter remained
powered. No peer was paired or connected during either scan.

An isolated read of the registered MAX77865 charger returned
INT_OK=0xcf and DETAILS_01=0x3b. The cable was online, while Samsung's
charge-status mapping classifies 0xb as discharging. The installed
fuel gauge still reported Unknown. Added the charger status mapping
and power_supply supplier relationship. The battery driver proposal
reads that status and propagates supplier changes to UPower.

Built both drivers against the ARM64 6.18 tree with W=1 and applied
the battery diff with zero fuzz. The actual mapping function passed
all 16 status nibble cases and an I/O failure case on the host.
The installed battery driver is built into the kernel. This turn
did not replace it or program any charging settings. Live status
reporting through UPower and physical charge transitions remain open.


## 2026-11-26 — MAX77865 charge state reaches Ubuntu UPower

Matched the build tree's baseline Linux Image byte-for-byte with the
installed BOOT payload. Rebuilt the kernel with proposal 0148 and
verified identical config, release name and sorted module export
table. The trial kept the embedded initramfs and both DTs. Verified
the replacement input module against its SHA-256, preserved the
original module, backed up the exact prior BOOT in recovery and
verified the new BOOT and protected partitions.

With the USB source online and the Qi source offline, a one-shot
charger read reported INT_OK=0xdf and DETAILS_01=0x33. The charger
and battery devices reported Full, while UPower reported
fully-charged at 99%. A same-boot RTC-woken s2idle returned with
the same state. A subsequent register read returned INT_OK=0xcf
and DETAILS_01=0x3b with USB still online. Both power supplies and
UPower changed to discharging without restarting or rebinding
either driver. The test changed no charge mode or current limit.

USB SSH, Wi-Fi, GDM and the location hub returned after suspend.
The DPU1 domain stayed active and full-panel PRIME imports still
passed in both directions. The built-in bottom speaker remained
the default output. No acoustic playback test or Qi charge trial
was performed. Removed the trial return timer and retained the
verified BOOT and input module.


## 2026-11-26 — Restore native touch at GNOME lock screen

The active GNOME Wayland session was locked and the stock screen
keyboard setting was enabled. The touchscreen was missing from
the Linux input list. The 2-0049 client existed, but STMFTS was
unbound. Targeted client and controller rebind attempts failed
with HSI2C transmit timeout on the first warm-boot command.

The Korean revision 10 stock DT and regulator tables identify
S2MPS17 LDO35 at 0x60 for the 3.3 V analog rail and LDO34 at 0x5f
for the 1.85 V I/O rail. The mainline DT's fixed supplies did not
control either output. Proposal 0149 registers the two regulators,
corrects selectors only when the respective rail is disabled, and
checks their readback. The board fragment replaces the fixed
supplies and orders initial registration analog first with a
1 ms enable delay before the I/O rail is registered.

Built the ACPM module for the running ARM64 kernel with W=1.
Read back the candidate BOOT and verified the protected partitions.
The Linux Image, initramfs and outer Samsung DT matched the prior
build. On boot both real rails reported enabled at their specified
voltages, STMFTS registered event2 and udev classified it as a
touchscreen. GNOME held the input device. The startup journal
still included STMFTS controller error events previously seen on
a working touch build.

The first lock-screen swipe reported no visible change despite
37 touch contacts in the diagnostic window. The subsequent physical
touch trial let the owner unlock the same Wayland session, and
logind confirmed LockedHint=no. No authentication settings were
altered. GDM, Wi-Fi and the location hub stayed active and the
bottom speaker remained the default sink. Retained the verified
BOOT and ACPM module and removed the trial return timer.

A separate earlier check found the BCM4773 accelerometer and light
reads returning EAGAIN while the daemon stayed active after suspend.
Restarting the location hub restored native IIO and packaged
SensorProxy responses without reboot. On a subsequent same-boot
RTC-woken s2idle cycle both IIO reads succeeded. The intermittent
loss of sensor readings and its relation to GNOME automatic
brightness remain to be reproduced and resolved.


## 2026-11-26 — Buffered BCM4773 acceleration and illuminance

A previous resume with missing hub samples left the packaged
SensorProxy waiting in synchronous IIO sysfs reads. Added triggered
scan buffers for acceleration and illuminance so those two consumers
can wait for reports without blocking the D-Bus main loop. Kept the
existing direct channels, mount matrix, lux units and compass trigger.

Built the direct-read and triggered variants for ARM64 with W=1.
Verified the model, current BOOT and existing module before
backing up and replacing only the SSI module. After reboot, the
stock Ubuntu udev rules selected both buffers and the packaged
SensorProxy enabled them. Checked three signed 32-bit accelerometer
axes, the ALS scan format and the lux scale of 1. SensorProxy
reported 9 lux. Also checked the compass scan interface, touchscreen
classification, and default bottom-speaker route.

The handset completed two RTC-woken s2idle cycles on the same
boot with no increase in suspend failures. Both sensors returned
live IIO data and SensorProxy responded with the buffers enabled.
It reported 9 lux and an undefined orientation with the phone
flat after the first cycle, then 0 lux and normal orientation
after the second. The light value matched the direct IIO reading
after both cycles. GDM, Wi-Fi and the location daemon were active.
These trials did not repeat the physical four-way rotation test
or reproduce the intermittent loss of reports from the hub.


## 2026-11-26 — Investigate black screen after sleep and a manual reboot

The previous boot completed the two RTC s2idle tests. USB SSH
still answered near the end of its available journal. GNOME
repeatedly reported the missing keyboard descendant in its unlock
dialog after resume. There was no new retained kernel trace or
power-key action for the reported failure. Those records do not
establish whether the later black screen came from display wake,
the unlock UI or a stall after the last captured activity.

On the following boot, three software DPMS off/on cycles reached
DRM Off/disabled and On/enabled. The installed power-key handler now
checks both DRM properties and retains its resume marker on an
unconfirmed wake. It logs receipt of a power-key press separately
from the confirmed display transition.

Backed up and replaced only the userspace power-key script and
restarted its service without replacing BOOT or restarting GNOME.
All 12 host power-key tests passed. Three further DPMS cycles passed
on the phone at panel brightness 12. A synthetic short press/release
fed to the same watcher woke the panel and it remained on after
eight seconds. The active session, its lock state, SensorProxy and
the default bottom-speaker route remained in place. This verifies
the display transition and the handler, with the physical key and
the original intermittent failure still to be reproduced.


## 2026-11-26 — Live CS47L93 jack and separate headphone UCM profile

Built the jack hooks against the source of the installed direct
receiver and speaker module for ARM64 with W=1. The trial's flattened
board tree differed only by the headphone jack opt-in. The kernel
Image, initramfs and outer Samsung DT were byte-identical. Verified
a fresh private BOOT backup and confirmed protected partitions
were unchanged across the BOOT-only write.

The codec registered both Madera clamp IRQ handlers and exposed
the standard ALSA Headphone Jack control. It reported off with no
plug present. The first UCM trial placed PCM 0 and PCM 2 in the
same HiFi verb. Even with ConflictingDevice set, the packaged
PipeWire card probe returned EBUSY from ABOX prepare and dropped
HiFi. WirePlumber consequently selected Voice and the earpiece.

Put the headphone PCM in a separate UCM verb and shared the
built-in microphone configuration. Stock ALSA and PipeWire
enumerated Standard, Voice and Wired Headphones. Standard regained
the default bottom speaker and built-in microphone. The phone
microphone detected 523, 733 and 1031 Hz in order while the bottom
speaker streamed those tones through PipeWire. The temporary
recording was removed after the check.

The corrected configuration survived an ordinary reboot with no
ABOX prepare errors. Wired Headphones was exposed as unavailable
while unplugged, with HiFi still selected. The two clamp counters
did not advance during a stationary observation. Retained the
tested image and removed the trial return timer. Physical
insertion, headphone acoustic output and headset mic capture
remain to be verified.


## 2026-11-26 — Locate microSD failure in SD identification

Rechecked the current wired-jack BOOT. The removable host scanned
from 400 kHz to 100 kHz but no MMC card device appeared. The port's
kernel has neither tracefs nor dynamic debug, so built the DW-MMC
module with a disabled-by-default, rate-limited probe for early SD
command results. Only the module and a temporary modprobe option
changed, with the original module backed up. The BOOT hash was the
same after reboot.

At 392.8 and 297.4 kHz, the controller completed CMD0, which requires
no card reply. CMD8 and CMD55 returned -ETIMEDOUT with the response
timeout bit (0x100). The trace captured no valid card reply. No MMC
card or block device appeared after the full scan. This places the
observed failure before the card's operation-condition negotiation
and rules out a filesystem or automount issue for this observation.
The test does not establish whether the tray contains responding
media or whether the card signals reach the socket.

Verified the mmc:block module alias, active UDisks2, GDM,
NetworkManager, the BCM4773 daemon, the wired jack control and the
default bottom-speaker route. No kernel error-priority messages were
present. Removed the diagnostic modprobe option so it stays off on
the next boot. Known-good physical media, card enumeration and
Ubuntu read/write operation remain to be tested.


## 2026-11-26 — Live MAX77865 charging indicator

Installed and checked the model-scoped udev rule and helper on the
running handset. The helper uses the standard Linux power-supply and
LED class devices. It sets the selected colour after switching the
other off, using the Korean stock low-power current codes. It skips
writes to channels already at the requested level.

In the live state the wire was online and the battery reported
Discharging at 99 percent in UPower. A battery change event cleared
a temporary red test level from 3 to 0 through the installed udev
rule. Both LED add events also settled without helper failures.
An isolated input fixture drove the same helper against the real
LED class and read back red 9 for Charging, green 1 for Full, and
both off for Not charging. The fixture never wrote charging settings
and restored the actual discharging indication. The blue channel
stayed at its prior level, the kernel error journal was empty and
the bottom speaker remained the default audio route.

The fixture verifies the colour mapping and PMIC readback. Optical
emission and physical plug or Qi transitions were not measured.


## 2026-11-26 — Bluetooth LE advertising and Wi-Fi after s2idle

Registered a temporary local GATT application and connectable LE
advertisement through the packaged BlueZ. The Broadcom controller
returned successful HCI status for the advertising data, parameters,
enable and disable commands. Both advertising trials ended with zero
active instances. The second trial ran after an RTC-woken s2idle cycle
on the same BOOT, with the successful-suspend counter up by one and
no increase in failures.

The test Mac's CoreBluetooth authorization remained notDetermined and
its client never started scanning. Neither trial established a peer
connection or exchanged a GATT value. The test advertisement was
removed and no device was paired.

Authenticated SSH over the phone's Wi-Fi address succeeded after
wake. The IPv4 default route used only Wi-Fi. A strict apt-get update
through that session exited zero with 33 index responses. No packages
were upgraded. The kernel logged one chanspec error before suspend and
one scan-suppression message after wake. GDM, the BCM4773 daemon and
the default bottom speaker remained available. The DRM panel reported
On with GNOME still locked after wake.


## 2026-11-26 — Live S2MM005 Type-C state on the wired-jack baseline

Traced the Korean Samsung board's 400 kHz HSI2C30 bus to the
secondary USI9 child at 0x10950000 and the controller at 0x33.
The driver issues combined reads of function state 0x20 and low-power
state 0x60 with the stock I²C byte order. Built it for ARM64 with W=1
and checked it with checkpatch. The BOOT candidate changed only the
USI9 bus, its I²C child and the Type-C status client in the decoded
tree. The Linux Image, initramfs and outer Samsung DT matched the
prior BOOT. The write was checked against fresh private backups.

With the Mac cable attached, repeated reads gave PD state 21
(SNK Ready), attached, sink, USB device, dry, and both VBUS short
flags clear. DWC3 remained configured at USB high speed and USB
Ethernet carried the SSH query. Unbound and rebound the status
client while keeping the USB gadget configured, and recovered the
same Type-C values. Wi-Fi, the wired-jack control and the default
bottom speaker remained available. Removed the trial return timer
and kept the verified image.

The diagnostic establishes the cable-state input needed for role
switching. Host operation still requires the standard Type-C role
path, DWC3 dual-role and xHCI support, board VBUS control, and an
actual USB peripheral test.


## 2026-11-26 — Live standard Type-C port and partner reporting

Built the Linux 6.18 Type-C class module against the running kernel.
The S2MM005 status module built with and without that class, both with
W=1, and passed checkpatch. Backed up the original module and installed
only the two new modules. BOOT remained byte-identical.

After reboot, the standard Type-C class reported a partner, device
data role and sink power role, matching the S2MM005 status with
the Mac attached. Both role attributes were read-only. The DWC3
gadget remained configured at high speed and carried USB SSH.
Unbinding the S2MM005 status driver removed the Type-C port and
partner. Rebinding restored them without disconnecting the gadget.

The phone then completed RTC-woken s2idle on the same boot with one
additional successful suspend and no additional failures. It retained
the partner and roles, read fresh S2MM005 status, and restored USB
Ethernet and Wi-Fi. The bottom speaker remained the default sink.
This was a port and partner reporting test. Physical cable insertion,
host switching and VBUS sourcing remain unverified.

A separate olddefconfig check resolved DWC3 dual role, USB role
switch, xHCI HCD and platform xHCI together. Those settings were
checked offline and were not installed in the running kernel.


## 2026-11-26 — USB gadget and resume on the DWC3 dual-role kernel

Built Linux 6.18 with DWC3 dual role, the USB role switch and
platform xHCI. In the first configuration, choosing in-tree
Type-C as a module also moved the Exynos USB PHY to a module.
The live candidate keeps that PHY built in and retains the
previously qualified Type-C class module. The kernel release and
module build list matched the previous kernel and no existing
exported symbols were removed. Preserved the battery-status patch
from the live kernel. The initramfs and outer Samsung DT were
unchanged. The only inner DT changes were the DWC3 role settings.

Installed after a fresh protected-partition backup and verified the
BOOT readback. The role provider registered and the DWC3 gadget
configured at high speed while S2MM005 reported device and sink.
The Mac read the USB ACM serial login prompt and authenticated
through USB Ethernet. UPower reported Full and the charging
indicator read back red 0 and green 1 on the live battery event.

The same boot completed an RTC-woken s2idle cycle with no increase
in failures. The Mac read the ACM login prompt again, USB Ethernet
had carrier and the Type-C partner still reported device and sink.
Wi-Fi returned to connected and the bottom speaker remained the
default output. The kernel logged one Wi-Fi scan suppression
during reconnect. The role provider was still registered and the
gadget configured when the trial return timer was removed.

The trial exercised the peripheral default. The role switch has no
userspace override in this configuration. S2MM005-driven host
switching, VBUS-supply control, and enumeration of a physical
USB peripheral remain to be verified.


## 2026-11-26 — S2MM005 role link and display wake after reboot

Built the status module for ARM64 with W=1 and passed checkpatch.
A host-side test checked all 256 combinations of role and safety
flags in the host interlock. The live BOOT changed only the graph
in the decoded board device tree. The kernel Image, initramfs and
outer DT stayed byte-identical. Verified fresh private recovery
backups and read back the BOOT write before booting Ubuntu.

The attached Mac was reported as a USB device connection and power
sink on the phone. The DWC3 gadget stayed configured with USB
Ethernet connected. Unbinding and rebinding the S2MM005 driver
produced two role-switch change uevents while the gadget stayed
configured. The Mac also read the handset's USB serial login
prompt. Removed the temporary automatic recovery timer after the
device-mode checks. No VBUS supply is specified in the tested
graph. Source power and USB host peripherals remain untested.

After the reported black screen and reboot, the previous boot
retained user-session shutdown messages, with no kernel records
or new pstore entry for the incident. The cause remains unresolved.
On the current BOOT, the active GNOME Wayland session completed
three software off/on cycles. DSI reported Off/disabled and
On/enabled, and the backlight reported level 12 after each wake.
An RTC-woken s2idle on the same boot increased the success count
by one with no increase in failures. DSI was On/enabled with
brightness 12. USB high-speed device mode, Wi-Fi and the default
bottom speaker remained available. The kernel logged a Broadcom
Wi-Fi scan-suppression error after resume. These trials did not
reproduce the black screen or exercise the physical power key.


## 2026-11-26 — Persist diagnostics for intermittent display wake failures

Tested a display marker written to ramoops pmsg before a normal
reboot. The recovered record contained the 64-byte uniLoader and
kernel startup trace. The uniLoader relocation code resets that
pmsg header before recording the current boot stages. This explains
why the userspace markers were missing from the recovered record.
Kept the startup trace and added a separate bounded, root-only
display log with synchronous writes.

On the SM-G955N, backed up and replaced only the power-key handler
and systemd sleep hook. The handset blanked and reported DSI
Off/disabled before suspend. An RTC alarm woke s2idle on the same
boot with one new success and no new failures. DSI reported On
after resume. The wake command also confirmed DSI On/enabled and
nonzero brightness. After a normal reboot, the private log had
mode 0600 and retained the ordered blank request, blank confirmation,
pre and post suspend hooks, wake IRQ, wake request and wake
confirmation. GDM, the power-key service, Wi-Fi, the USB gadget and
the default bottom-speaker route were present.

The 13 power-key tests passed, including log permissions, ordering
and the size limit. The sleep hook passed shell syntax validation.
This verifies ordinary reboot retention and one RTC wake from a
blank display. The intermittent black screen and physical-key wake
remain unverified, as does retention after a forced reset during
a kernel hang.


## 2026-11-26 — Live CSISx4 DMA common setup and front link regression

With the camera bus held at 133.25 MHz, read all three CSIS1 gates,
the DMA gates and the two DMA Q-channels individually. The mux
reported 0x10, each gate 0x00200000 and each DMA Q-channel
0x003f0003. The clock returned to 33.3125 MHz after each read.
Compared the earlier stalled common trial's source and found that
its read path bypassed the bus clock hold.

The new explicit common-control mode read 0x00000004 from
0x12ce0008 with the clock hold and gate checks. A second mode
applied the stock arbitration, processing, SRAM split and matrix
fields with the receiver disabled, read the values back and
verified all four original registers on restore. The following
read again returned 0x00000004. The ARM64 module build passed
with W=1. Loaded it only as a temporary one-shot module.

The default link test then received two front-sensor frames with
frame-start and frame-end events, no receiver errors and PHY
status 0x000000f0. All virtual-channel DMA remained disabled. The
sensor rails, shared PHY and camera clock returned to idle.
GDM and Wi-Fi were active and the bottom speaker stayed the
default output route. No BOOT write was made. Pixel transfer
into a mapped buffer and a V4L2 capture node remain unverified.


## 2026-11-26 — Front camera VC0 DMA completion and buffer comparison

Built the opt-in VC0 test against the 6.18 handset kernel with W=1.
The test programs the stock RAW10 format, points all eight slots at
one 4 MiB CAM0 mapping, checks its page translations, and verifies
the expected 918 rows and the memory after the frame. It waits for
DMA abort acknowledgement and the active bit to clear before CPU
access or unmapping. It exports no pixels.

The first trial enabled DMA before the sensor started. It reported
a VC0 DMA frame end with an ECC and missing-frame-start indication
from the receiver. Changed the sequence to keep VC0 DMA disabled
until an initial CSI frame ends and to examine the subsequent DMA
events. A coherent buffer and a streaming mapping with explicit
CPU synchronization both retained their initial values. The final
streaming test saw two VC0 DMA completions (source 0x111), receiver
start and end with no errors during capture (0x01100000), and
active DMA format 0x8. Abort was acknowledged and output went
inactive. None of the 918 rows changed, and the tail retained its
sentinel. The test returned EIO. No CAM0 IOMMU fault was observed
in the scoped trial log. These results do not establish where
the hardware write was lost.

The temporary module released its resources and the camera bus
returned to 33.3125 MHz. Re-ran the link test with DMA disabled
and received two error-free CSI frames. The shared PHY and sensor
rails returned to idle. GDM and Wi-Fi were available and PipeWire
reported the bottom speaker as the default route. No BOOT write
or persistent module installation was made. V4L2 pixel capture
remains pending.


## 2026-11-26 — Front camera writes with CAM0 runtime PM held

The installed CAM0 System MMU was runtime-suspended while the
buffer-only consumer retained a translated domain. Changed the VC0
test to resume that provider under the held camera bus clock and
keep the runtime PM reference through DMA stop and unmap. It
reported active during capture and returned to suspended after
the test. No CAM0 IOMMU fault appeared in the scoped journal.

Both storage modes delivered real buffer writes. The mode with
PACK12 set changed all 922 rows at 2448 bytes per row, and the
memory beyond 2,257,056 bytes retained its sentinel. The mode with
PACK12 clear changed all 922 rows at 3264 bytes per row, with its
sentinel intact beyond 3,009,408 bytes. In the latter mode the
little-endian 16-bit samples varied and were all within the 10-bit
range. The sensor mode reports 1632 by 918. The extra four rows
are part of the measured write extent. Their placement relative to
the active image has yet to be verified, so no crop is defined.

The ARM64 module built with W=1. The 16-bit test passed before and
after an RTC-woken s2idle cycle on the same boot. The receiver,
common DMA and clock state were restored and the front sensor rails
returned to idle. USB device mode, Wi-Fi, GDM and the default
bottom-speaker route were present. The one-shot test discarded the
pixels and left BOOT and installed modules intact. A V4L2 capture
device and camera app operation remain pending.


## 2026-11-26 — Front-camera V4L2 read device and BOOT trial

Built both drivers with ARM64 W=1 in the running and media-enabled
6.18 configurations. Rebuilt the USB dual-role configuration with
the media modules enabled, and checked the two-lane reciprocal
graph in the packed trial DT. Verified the private protected
partition backups and the BOOT readback before starting the trial.

The first trial retained the buffer-only CAM0 node alongside the
video receiver. Boot registered both consumers and reported a
kernel paging fault in queued_spin_lock_slowpath from
exynos_iommu_attach_device during deferred System MMU probe.
USB and GNOME initially came up. The native sensor module had
already loaded and this kernel did not permit module unloading.
The media sensor and video read test therefore did not run.
Requested a recovery reboot for rollback. Recovery did not
enumerate and the USB serial port did not return a prompt.

Changed the fragment to disable the buffer-only node when V4L2 is
enabled. Built and decoded the corrected candidate to confirm a
single enabled CAM0 consumer. The application-facing test still
requires a boot of that candidate with the media sensor module
selected before automatic camera probing.


## 2026-11-27 — Regression check for the CAM0 BOOT failure

The Exynos System MMU driver in this build stores one master and
one owner-list node per controller. A second CAM0 consumer reuses
that entry for a different owner. The board now gives the V4L2
receiver sole ownership, and the BOOT preflight checks the actual
embedded Linux device tree before reaching ADB.

The preflight rejected the BOOT that caused the paging fault.
It accepted the corrected single-consumer candidate, the retained
USB role-link restore image and 189 other local BOOT artifacts
with the expected Android header. Tests covered a disabled second
consumer, a disabled ancestor and mixed IOMMU specifier lengths.
The rejected image also failed through the normal probe command
before it attempted any ADB call.


## 2026-11-29 — Restore and verify the retained BOOT after the camera trial

After the owner entered TWRP, matched recovery and bootloader identity
and verified a fresh raw backup of the current BOOT and protected
partitions. EFS and PARAM already differed from the earlier backup.
Used the fresh hashes to verify both were preserved across the
BOOT-only write. Restored all 40 MiB of the known-good BOOT, with the
full readback matching the saved active USB role-link receipt.
RECOVERY, EFS, CPEFS, RADIO, PARAM and MISC all matched their
pre-write hashes. USERDATA was outside the restore.

Ubuntu returned on the restored BOOT. GDM, the power-key service,
USB device mode, the serial login prompt and Wi-Fi were present.
The kernel journal showed no CAM0 attach fault or kernel Oops.
Removed the temporary V4L2-trial recovery timer. PipeWire still
reported the bottom speaker as default.

The native one-shot camera check received two DMA completions and
read back 922 rows of varying, little-endian 10-bit samples at 3264
bytes per row, with the buffer tail intact. The receiver, DMA common
state and clock were restored and the sensor rails returned to idle.
The V4L2 node was absent by design on the restored BOOT. The revised
single-consumer V4L2 candidate has yet to be validated on the handset.


## 2026-11-29 — Live V4L2 front-camera reads and automatic loading

The corrected BOOT enables only the CSIS1 video device as a CAM0
consumer. A trial-specific module blacklist kept the native sensor
from binding first on a kernel without module unloading. The
reviewed media kernel and paired board tree passed BOOT preflight.
TWRP ran automatically. Verified fresh partition backups and
readback before starting Ubuntu.

Loaded the matching media modules, sensor and CSIS1 receiver.
V4L2 QUERYCAP and G_FMT identified the front camera on video0 and
reported BG10 at 1632 by 922 with a 3264-byte stride. Each of two
blocking reads returned 3,009,408 bytes with varying 10-bit
samples. The test did not save raw pixels.

Installed the paired modules for the running kernel and preserved
the previous native sensor module. The board-scoped systemd unit
explicitly loads the media sensor and receiver. After a normal
reboot, two reads worked from the Ubuntu account. Two more worked
after an RTC-woken s2idle cycle on the same boot. CAM0 returned to
runtime suspended after capture. USB serial, USB Ethernet, Wi-Fi,
GDM, Bluetooth and the front camera unit were available. PipeWire
retained the bottom speaker as default. The checked kernel log
showed no CAM0 fault or Oops. Removed the recovery timer and left
the tested BOOT installed.

V4L2 exposes blocking single-frame reads. Video queue streaming,
desktop preview, the four extra rows and the rear camera remain
open.


## 2026-11-29 — Live front-camera MMAP streaming

Built videobuf2 and the CSIS1 module against the installed 6.18
kernel with W=1. Also built the receiver without videobuf2 and
without the media core. The media configuration selects the four
videobuf2 modules. The deployed build kept BOOT byte-identical and
backed up the working read-only receiver module. The first module
revision failed probe because videobuf2 rejected its queue limit.
Used the kernel default buffer limit for the verified revision.

An unprivileged Ubuntu process queued four mmap buffers on video0,
then dequeued and requeued 18 frames twice with STREAMOFF between
runs. It checked the sequence, payload size and sample range and
variation. Throughput was 8.7 to 9.0 frames per second. Both runs
passed again after same-boot RTC-woken s2idle at 9.0 to 9.1 fps.
Blocking V4L2 reads also passed after the streaming runs. CAM0
returned to runtime suspended, with no CAM0 fault or kernel Oops
in the scoped journal.

Ubuntu GStreamer used v4l2src in mmap mode and converted 20
BG10 frames with the packaged Bayer plugin to an in-memory sink.
Extracted the plugin temporarily from the downloaded Noble package.
No images were saved and no camera application preview was tested.
GDM, Wi-Fi, USB device mode and the default bottom-speaker route
were available. Removed the temporary module rollback timer.
The active-image crop, higher-rate capture and rear camera are open.


## 2026-11-30 — Front Camera application on installed GNOME Wayland

Installed the official Noble GStreamer plugins and a localized
Front Camera desktop entry. Desktop-file validation and Gio
application discovery passed. The launcher used the existing GNOME
Wayland compositor and submitted live frames from the unprivileged
V4L2 MMAP pipeline. In a locked session, buffer attach requests
established protocol activity only. In an unlocked session, long
runs could submit hundreds of buffers. Screen appearance and
camera integration with generic GNOME applications were not observed.

A 60-second test originally stopped after 567 attachments and an
earlier short test also exited with EIO. The diagnostic captured
DMA status 0x011011 with zero DMA error code and CSI status
0x01100000. That pattern carries DMA abort done and the FIFO
interrupt while VC0 DMA frame end is absent. Clearing stale status
and checking for a fresh abort acknowledgement still reproduced
the pattern after 392 attachments on a second long test. The next
revision discards that incomplete frame only after DMA stop is
confirmed and allows at most three consecutive retries. DMA
buffer extent, IOMMU and timeout checks still apply.

The deployed rear camera ROM identifies an S5K2L2. Compared the
stock sensor and companion wiring against the disabled HSI2C1
definition in the 6.18 SoC tree. The live frontend has no rear
I2C adapter or rear V4L2 capture. Rear power-up, capture and
autofocus remain open.

Built the retained module with W=1 and rebooted with byte-identical
BOOT and RECOVERY. On the modified driver, two 160-frame GStreamer
conversion runs completed. Two 70-second GNOME Wayland runs
submitted 711 and 706 buffers. Each logged one discarded incomplete
frame and continued until the test stopped it. CAM0 returned to
runtime suspended after each run. The scoped kernel journal showed
no fatal capture, DMA-stop or IOMMU errors during these tests.
Removed the temporary module rollback timer after verifying the
installed module and partition hashes.

The same Ubuntu boot reported connected Wi-Fi, configured USB and
the built-in bottom speaker and microphone as default PipeWire
nodes. APT dependency checks passed. The upgrade simulation
reported 45 upgrades and zero removals.


## 2026-11-30 — Rear camera HSI2C1 boot trial

Confirmed that the retained device tree contains HSI2C1 at 0x10990000
with status disabled. Compared the trial DTB to that exact tree.
The delta only enables HSI2C1 and adds the I2C child-cell definitions
and 400 kHz bus frequency. The kernel and embedded initramfs match
the preceding BOOT byte for byte. No sensor clients or second CAM0
IOMMU consumer were added.

The trial BOOT was written and read back through TWRP after taking
fresh verified partition backups. After boot, the Mac saw the USB
ACM device, which the unchanged initramfs creates after its model
check. The Mac did not receive a serial login or diagnostic response,
USB Ethernet did not come up, and the known Wi-Fi routes timed out.
The controller registration remains unverified.

Samsung's camera I2C clock path uses a PERIC1 Q-channel at offset
0x3004, while the 6.18 camera I2C clock definition gates the IP
clock at offset 0x202c. The 6.18 driver reads the I2C registers while
probing, before any I2C client needs to be present. The difference
needs live clock readback or an early trace to determine whether
it explains the stalled boot.

The nine-minute automatic recovery window elapsed without TWRP
enumeration. The verified preceding raw BOOT and protected partition
backups are retained. The trial fragment stays outside the
deployment. TWRP access is required to collect the retained console
and restore the preceding BOOT.


## 2026-11-30 — Recover the rear-camera trial and identify the boot failure

After physical TWRP entry, captured the preceding Linux 6.18
`dmesg-ramoops-0` separately from Samsung recovery's last log.
The retained record shows USB gadget creation, a readable UFS
Ubuntu root, successful Panfrost EGL setup and a linear DMA-BUF.
After the root mount, it records DECON joining its IOMMU group,
then a DPU1 System MMU read page-table-walk fault at
`0xcc0b0580` and a kernel panic. This address is inside the
firmware framebuffer's direct IOVA range. The record supplies
no evidence of an HSI2C1 probe failure. Whether the I2C change
affected the timing of the display handoff is unresolved.

The first restore attempt stopped before writing after seeing a
protected-partition hash mismatch. Compared verified backups
from the two TWRP entries. EFS and PARAM each differed by one
4 KiB block, with the source of the changes undetermined.
Made a fresh verified protected baseline, restored only the
preceding raw BOOT, and matched the entire BOOT readback hash.
All protected partition hashes, including EFS and PARAM, matched
the fresh baseline after the restore.

The restored kernel booted into an active GNOME Wayland session.
USB networking and Wi-Fi worked. DECON and DPU1 were runtime
active and the IOMMU group reported the original direct IOVA
range. The scoped boot log contained no repeated DPU1 fault.
The front camera passed two independent 18-frame V4L2 MMAP
runs at 9.5 and 9.7 fps. The built-in bottom speaker remained
the default audio node. Removed the rear-I2C trial recovery
timer. Rear sensor capture remains unverified.


## 2026-11-30 — Rear I2C enumeration and automatic rollback

Scoped the rear-camera trial to HSI2C1, disabled DECON handoff,
and stopped in the initramfs after the read-only UFS check. The
ARM64 Image was unchanged. The initramfs added a read-only USB
query for the adapter name. DT comparison showed only the trial
boot arguments, the disabled DECON node and the HSI2C1 changes.
No S5K2L2 or 73C3 client was declared.

USB serial reported `SM-G955N REAR I2C i2c-0 exynos5-i2c` and
`Read-only check complete`. The initramfs returned to TWRP
automatically. Verified the protected partitions and restored
the entire previously working BOOT. Normal GNOME, connected
Wi-Fi, USB, and two independent 18-frame front-camera streams
were available again. Registration on a boot with DECON active
and communication with the rear sensor and companion remain open.

On the restored desktop boot the one-shot readback found the
66.625 MHz controller input clock, forced-on gate and asserted
Q-channel even while the rear controller was disabled. The
S2MPB02 BUCK2 enable bits and all twelve sampled rear LDO enable
bits were clear. For example, the dormant sensor analog LDO11
selector was 0x58, corresponding to 2.8 V. Samsung's normal-on
sequence explicitly selects 2.95 V for that rail. These idle
readings do not qualify a powered sequence or the companion's
voltage selection.

Applied proposal 0150 to the matching 6.18 Exynos IOMMU source
and compiled the object with W=1. It records the programmed
page-table base and software L1 descriptor for a DPU1 fault.
It was not installed and does not claim a fix for the display
panic. The verified desktop BOOT retains the current translated
DECON/Panfrost path.


## 2026-11-30 — Cold S5K2L2 sensor identification

Compared the Korean board's cold 2L2/C3 sequence and S2MPB02
controls with the live idle register values. Added opt-in rear
supplies, active-low resets and 26 MHz sensor and companion
clocks. The trial uses the stock C3 default core voltage of
0.8 V. It reads three bytes starting at sensor register 0x0000
and follows the stock rail shutdown order without loading a
mode or enabling a stream. Both camera modules built with W=1.

The first read-only BOOT lacked the regmap-I2C module and
packaged the camera modules under an absent initramfs directory.
Moved them to the existing /bin directory and included the
matching regmap-I2C dependency. The second trial read model
0x20c2 and revision 0xa3. It reported power-off complete, then
faulted in devm clock-array release. The I2C probe had passed a
stack array to devm_clk_bulk_get. Automatic recovery began and
did not finish after the Oops. The owner entered TWRP, where
the preceding full desktop BOOT was restored and verified before
trying the driver again.

Allocated the retained clock array with device-managed memory
and kept the inactive diagnostic binding after a successful ID.
The follow-up also logs a read-only S2MPB02 supply snapshot
after the identification.

With the fix, USB serial again reported S5K2L2 model 0x20c2,
revision 0xa3 and successful power-off. The following register
snapshot showed BUCK2 and all twelve LDO enable bits clear.
The retention selector moved to 1.05 V and sensor analog to
2.95 V, as requested by the stock cold sequence. The USB record
contained no Oops, abort or rear-camera probe errors. Read-only
UFS verification completed.

The handset then returned to TWRP without intervention. The
entire preceding desktop BOOT was restored and matched its
recorded hash. No camera CSI receiver or IOMMU owner was added
by the trial. Rear capture, autofocus and the simultaneous
desktop and rear-camera boot remain open.


## 2026-11-30 — Rear S5K2L2 frame-counter qualification

Generated the global table and 2016×1512 30 fps mode from the
stock Set B source. Checked 733 global transactions, eight
bursts, the 1,186-byte maximum transfer and the 12.288 ms delay.
The diagnostics ran in a read-only initramfs with DECON disabled
and without adding a CSIS0 receiver or another IOMMU client.

The existing Exynos8895 HSI2C driver timed out on transaction
13, the first and largest burst. Small sensor ID transactions
and the power-down sequence still passed. Samsung's reference
driver limits the polling TX FIFO to 16 bytes and checks the
FIFO-full bit in the IRQ handler. The 6.18 variant assumes a
64-byte FIFO. Proposal 0151 adds a camera-specific 16-byte
variant without changing the ordinary Exynos8895 compatible.
Rebuilt the kernel with the same configuration, release and
exported symbol versions. The repeat used the same initramfs
and setfile with the new variant selected only on HSI2C1.

The repeat read sensor model 0x20c2 and revision 0xa3, then
observed eight changes in the sensor frame counter and verified
the standby value. The shutdown snapshot showed all thirteen
rear rail enable bits clear. No HSI2C timeout or camera kernel
fault appeared in the retained USB log. The handset returned
to TWRP automatically and the entire original desktop BOOT
matched its hash after restoration. This proves that the sensor
generates frames; reception on CSIS0, DMA payload, V4L2 capture
and autofocus remain unverified.


## 2026-11-30 — Rear CSI link and 73C3 status

Used the verified 16-byte HSI2C kernel and the same rear setfile
with the desktop DECON handoff disabled. The CSIS0 probe armed
after identifying receiver version 0x05000000. With a 133.25 MHz
CAM clock and Samsung's four-lane settings, it held all four VC
DMA channels inactive and restored the previous 33.3125 MHz CAM
rate on exit. The initial attempt rejected the v5 receiver
because the older guard selected the front receiver version.

The sensor reported eight frame-counter changes at 2016×1512
and returned to standby. Selecting Samsung's VC-and-data-type
interleave mode did not produce any frame-start or frame-end
events at CSIS0. The PHY status stayed at 0x000000f1 across
the poll window. All observed stop-state bits therefore remained
asserted while the sensor was streaming. The C3 companion
responded over I²C at 0x3d with ID 0x73c3 and its stream control
read 0x0000. This is consistent with Samsung's separate
companion firmware and stream-enable stages still being needed.

The first ROM trial lacked the modular SPI controller. Including
spi-s3c64xx bound the ROM driver at SPI0 chip select zero.
The initial large reads then timed out in PIO with 53- and
63-byte requests. The follow-up split ROM reads into the same
five-byte units that already passed module identification.

The arm64 builds passed with W=1 for both the headless receiver
and the existing V4L2/VB2 configuration. Automatic TWRP return
and exact desktop BOOT readback passed after the isolated trials.
In between, the restored desktop re-registered the front camera
and completed two 18-frame V4L2 captures. After the final
bulk-read trial the desktop BOOT hash matched, but networking
and the USB console did not respond on that restart. The
five-byte ROM trial is built and still needs hardware validation.


## 2026-11-30 — Rear ROM CRC and stock C3 firmware selection

With the verified five-byte SPI0 reads the long-transfer timeout
did not recur. A fixed 0x170-byte header checksum failed.
Samsung's read path uses 0x1df as the inclusive header end for
calibration map versions below five and the FROM header end
field for later maps. Applying that rule passed the actual ROM
header checksum. The LY firmware start and end were both
0xffffffff, so the diagnostic rejected the range before reading
any firmware payload.

The known S5K2L2 and S5K3H1 pairing selects
companion_fw_2l2_3h1.bin in the stock driver. Extracted it from
/vendor/firmware in the locally retained stock system image and
matched it byte-for-byte to the earlier inventory. It has
228944 bytes, trailer revision F12LLKI0122 and SHA-256
e87145a3ba903f3b509bf447c9e791906a8a2a65fe195cee63cca918e79f5212.
The stock little-endian trailer contains CRC32 0xca772198,
which matched the CRC of all bytes preceding the trailer
checksum. The binary stays in ignored local artifacts. SPI1
transport, C3 SRAM hardware checksum, companion stream enable
and CSIS0 reception remain unverified.

Both read-only BOOT trials returned automatically to TWRP.
Restored the full preceding Ubuntu BOOT, verified its hash
and confirmed two 18-frame front-camera V4L2 MMAP runs, GDM
and Wi-Fi on the restored Ubuntu system.


## 2026-11-30 — C3 SPI1, SRAM, firmware start and CSIS0 packets

The stock GPC3-5 SPI1 endpoint reported 0x73c3 at 1 MHz,
matching the companion ID read over I2C. The SRAM test initially
could not resolve the firmware loader symbols. The initramfs
now loads firmware_class when modular, and an ordinary sensor
probe can still build without depending on the firmware loader.

The 73C3 received all 228944 stock firmware bytes. Its pre-start
hardware CRC for the payload was 0xca772198, matching the trailer.
One trial stopped at the stream guard because SPI1 reported a
different state from I2C. The revised driver reads stream
control over I2C as Samsung does, keeping SPI1 for SRAM, CRC
and the boot signature. The ARM remap and start sequence changed
the signature from 0x00a0 to 0x10a1. I2C reported streaming off.

In the joint trial the companion entered and left stream mode
as requested, the S5K2L2 counter advanced eight times, and
CSIS0 saw both frame-start and frame-end with DMA off. The
receiver reported two frames and status 0x18, which Samsung
decodes as overflow and wrong configuration. This confirms
packets reach CSIS0 through the active 73C3.

Programming the stock VC1 RAW10 and VC2 USER mappings,
including the eight USER rows in the Korean Dream2 mode,
removed the wrong-configuration status. Two more frame
boundaries arrived with only RX overflow (0x10) reported.

Raising the diagnostic CAM bus rate to 266.5 MHz removed RX
overflow in its first reception window. The same log showed a
second init after the first observer exited, during sensor
streaming, and reported ECC there. Keeping the completed observer
loaded until recovery removed that second arm. The repeat
received six frames with frame-start, frame-end, zero receiver
errors and every DMA channel disabled. CAM clocks returned to
33.3125 MHz. The sensor reached standby, the companion reported
stream off and the supply snapshot showed its rails disabled.
This qualifies packet reception. Pixel DMA and a rear V4L2
device remain outside these trials.


## 2026-11-30 — Rear RAW10 buffer aperture and VC0 diagnostics

The rear 2016×1512 RAW10 mode requires more than the 4 MiB
reserved by the front-only diagnostic. With the front node
disabled and the buffer-test node as the single CAM0 owner,
the standard noncontiguous DMA allocator provided one 8 MiB
IOVA. All 2048 IOVA pages translated to the expected physical
pages. Both IOVA boundaries were unmapped afterward. The
buffer-only trial left the sensors powered off.

The separate capture trial holds the CAM0 supplier active,
checks the mapped pages and all eight VC0 slot addresses, and
waits for a receiver frame-end before arming DMA. Capture
checks the completed frame, the abort acknowledgement and the
trailing sentinel, preserving the mapping if the engine fails
to stop.

On the first capture boot the I2C ID was 0x73c3, but the first
SPI1 ID was 0x00c3. The safety check stopped before uploading
firmware or enabling pixel DMA. The companion rails turned
off and the receiver timed out waiting for its first frame.
The bounded SPI1 readback retry still requires the full chip
ID before firmware access.

The repeat read the correct SPI1 ID, matched C3 SRAM CRC
0xca772198, and armed VC0 after the first receiver frame-end.
The engine reported two completions with DMA error status
zero. Abort was acknowledged and output became inactive.
The 16-bit container held 1512 written rows at 4032 bytes
per row. The tail sentinel was intact, first-frame samples
varied, and none exceeded 10 bits. The companion and sensor
then stopped and powered down. The test did not publish a
rear V4L2 device or capture compressed color video.


## 2026-11-30 — C3 firmware transfer latency

Batched the 32-byte SRAM write packets in groups of 32 while
preserving an independent chip-select assertion per packet.
The unchanged SPI driver took 31580 ms at nominal 1 MHz and
31579 ms at nominal 8 MHz. With high-resolution timers
disabled and HZ=250, its per-packet sleep consumed one tick.

Proposal 0152 selects the existing bounded microsecond PIO
wait only for the camera SPI compatible, preserving the
Exynos850 fallback's register layout and divider. At nominal
8 MHz the 228944-byte upload took 314 ms. The internal
CRC remained 0xca772198 and the firmware signature changed
from 0x00a0 to 0x10a1 with stream control still off.

The earlier RAW10 capture trial returned automatically to
TWRP and the restored Ubuntu BOOT matched its recorded hash.
GDM and Wi-Fi returned, and the front camera captured two
independent 18-frame V4L2 MMAP sequences on that BOOT.

The fast SPI1 and pixel DMA trial repeated the 314 ms upload,
matching CRC and firmware signature. It completed two VC0 DMA
frames with zero DMA error status and confirmed the stop.
The translated buffer held 1512 RAW10 rows at a 4032-byte
stride with its trailing sentinel intact.

## 2026-11-30 — Rear V4L2 MMAP

SM-G955N Linux 6.18.0 read-only trial with DECON disabled and
CSIS0 as the sole CAM0 owner. The rear node reported 2016×1512
BG10. STREAMON, dequeue, requeue and STREAMOFF succeeded in
two groups of 18 frames (7.1 and 7.0 fps including startup
and sample checks). Each frame had the expected size and
sequence and variable 10-bit samples. Both starts verified
C3 SRAM CRC 0xca772198. The receiver restored the PHY and
33.3125 MHz CAM clock after both streams. No camera DMA
error or kernel fault appeared in the captured trial log.

The trial returned to TWRP automatically and restored the
original Ubuntu BOOT with matching full-partition readback.
This validates the rear-only kernel path. A shared front/rear
Ubuntu topology and rear desktop applications are pending.

## 2026-11-30 — Front/rear V4L2 sharing

The ARM64 receiver module built with W=1. The read-only
6.18 SM-G955N trial enumerated both receivers with exactly
one CAM0 IOMMU client. Captured front, rear, then front again,
in two batches of 18 frames per selection. Every conflicting
STREAMON returned EBUSY. All 108 buffers had valid sequences,
sizes and varying 10-bit samples. The rear ran at 6.9–7.1 fps
and the front at 8.5–8.7 fps, including stream startup and
sample checks. No camera DMA, IOMMU or kernel fault was
reported in the capture log.

Automatic TWRP return restored the full working BOOT hash.
The first rear-only restore also passed two 18-frame front
sequences on Ubuntu with GDM, Wi-Fi and the bottom speaker
route available.

Prepared a separate desktop candidate using the same kernel.
Its DT preserves the original boot arguments and the DECON,
USB and GPIO key nodes. The isolated trial used GCC built-in
macros while preprocessing the DTS, which changed Linux GPIO
key properties into invalid names. The desktop DT was built
with -undef and compared against the original key properties.

Staged the matching video and SPI modules, local C3 firmware,
and launchers in Ubuntu with a rollback copy of replaced files.
The device did not re-enumerate on the subsequent recovery
request, so the desktop candidate was not written to BOOT.
Both cameras in GNOME and the desktop reboot and suspend tests
remain to be verified.

## 2026-11-30 — Dual camera desktop boot and RTC resume

TWRP reported the G955N bootloader. Verified the original
full BOOT hash and protected partition backups before writing
the desktop candidate and reading it back. The first normal
boot exposed the front receiver but deferred the rear sensor
because the existing torch module did not provide comp-avdd.
Installed the S2MPB02 rear-rail module already used in the
read-only trial, preserved the old module in the rollback
directory, and rebooted normally.

The front, rear, front MMAP sequence produced 108 verified
frames on Ubuntu. Each competing STREAMON returned EBUSY.
In the unlocked GNOME Wayland session, the separate front
and rear previews submitted 52 and 63 buffer attachments
over their respective test windows. Both released CAM0
and returned its IOMMU to runtime suspend. The kernel
error-priority journal was empty through this test.

The kernel logged s2idle entry and exit 20.61 seconds apart.
The boot ID was unchanged, and the resume hook reported the
RTC alarm as the wake source. A second MMAP sequence after
resume verified another 108 frames across both cameras.
The desktop had locked by then, and each preview attached
two Wayland buffers during that locked-session check.

A Wi-Fi scan request reported the driver's suppressed scan
state during resume. NetworkManager reported the interface
connected. A subsequent scan returned ten networks and
logged no new kernel errors. Retained the dual-camera BOOT
after the tests, recorded its full hash, and removed the
temporary recovery timer. Both V4L2 nodes remained available.

## 2026-11-30 — Live Linux 6.18 GNSS orbit assistance

Installed the mainline LTO unit and helper with backups of
the replaced files. GeoClue's socket request triggered a
verified HTTPS refresh. A second request reused the fresh
cache. The handset's GPS HAL returned success for UTC,
coarse location and the 119431-byte XTRA injection.

The direct socket acquisition emitted no NMEA records. A
separate request using GeoClue's desktop demo returned the
coarse network estimate and the relay counted 290 NMEA
sentences. Both acquisitions returned -1 from the vendor stop
call. No satellite report or location fix was received in
these indoor tests. No coordinates or vendor data were
recorded in the repository.

The earlier Wi-Fi scan refusal on s2idle resume coincided
with DHCP scanning suppression in brcmfmac. NetworkManager
obtained a new lease and activated the link six seconds
after wake. A subsequent scan worked without changes to
DHCP, Wi-Fi power management or logging.

## 2026-11-30 — Battery current through Linux power_supply and UPower

Read the signed MAX77865 current registers using a temporary
read-only probe. With USB online and the battery at 99 percent,
the three instantaneous values were zero and the average was
slightly negative. Confirmed the Korean revision 10 source
inherits a 10 milliohm shunt. Neither the probe nor the driver
writes charger limits or modes.

Proposal 0153 built against ARM64 6.18 with W=1. The full
kernel build preserved the config, release and exported module
symbols. The only DT change was the fuel-gauge shunt property.
Verified the previous camera BOOT hash and took fresh recovery
backups before writing and reading back the new BOOT.

On the new boot, Linux reported +2656 µA instantaneous and
+4531 µA average with the charger Full. UPower reported
fully-charged and measured an energy rate of about 7 mW.
The front/rear/front test verified 108 MMAP frames. GNOME
Wayland received 65 front and 60 rear preview buffer
attachments. The kernel error-priority journal was empty.

The handset entered s2idle for 21.35 seconds and returned
with the same boot ID, both cameras registered and Wi-Fi
connected. Linux and UPower then saw Discharging and
instantaneous current was zero. The Linux NFC family also
passed CORE_RESET, CORE_INIT and discovery start/stop.
Retained the BOOT and removed the temporary recovery timer.
These measurements cover gauge reporting and controller
discovery. Physical Qi charging and NFC tag operations
are still unverified. The microSD host is registered but
no removable card enumerated on this handset.

## 2026-11-30 — Actual Ubuntu upgrade, normal reboot and s2idle

Updated all configured signed APT indexes and installed 45
package updates with zero additions or removals. The upgrade
included NetworkManager, ALSA userspace, Firefox and ChatGPT.
Both dpkg audit and apt dependency checks passed. The full
BOOT hash matched before and after the ordinary reboot. This
was a Noble package upgrade. GNOME, Mutter and PipeWire did
not have upgrades in this transaction.

With the new NetworkManager, two intentional disconnect and
reconnect cycles restored the same profile at 5745 MHz and
downloaded 254968 bytes each over interface-bound HTTPS.
Wi-Fi auto-connected after reboot. The Wayland EGL client
reported Mali-G71 Panfrost, and DECON exposed the connected
DSI output. Front, rear and front MMAP captured 108 verified
buffers after reboot, and both Wayland previews attached
buffers. A silent PipeWire playback completed while the
microphone captured 225280 bytes, which were discarded.
This exercised stream operation without an acoustic test.

After 19.88 seconds in s2idle, the same boot restored USB
SSH, Wi-Fi and GNOME. Ubuntu's SensorProxy still reported
accelerometer and ambient light support. The single Wi-Fi
DHCP scan suppression message recurred during reconnection.
On-device modinfo had failed for the unprivileged user
because generated kmod indexes had inherited umask 077.
Regenerated them with umask 022 and verified ordinary-user
module lookup for MMC and both camera modules. The offline
image stager now supplies the same umask explicitly.

## 2026-11-30 — MicroSD controller clock-gate comparison

An opt-in read-only MMC trace on the installed 6.18 BOOT
showed Exynos FORCE_CLK_STOP bit 4 set during CMD0, CMD8
and CMD55 at 392.8 and 297.4 kHz. The Samsung source
disables this gate at identification rates of 400 kHz or
less. The controller's power and card clock enable bits
were already set in both trials.

Proposal 0154 built with W=1 and changed the gate to zero
during the same commands on the handset. CMD0 still
completed. CMD8 and CMD55 still timed out with response
timeout status 0x100. The slot did not enumerate a block
device. This tests the clock-gate difference only. It
cannot establish which of a card, socket signals, or
another controller condition accounts for the absent reply.
The two previous MMC modules were restored with matching
hashes and the diagnostic module option was removed.

## 2026-11-30 — GPS retest and fingerprint prerequisites

After the actual package upgrade, a 180-second standard
GeoClue request first activated a receiver instance that
emitted no NMEA. Its next activation reused the validated
LTO cache, injected 119431 bytes and ended with a clean
HAL stop after 1029 NMEA sentences. GeoClue continued
reporting a coarse network estimate. No satellite report
or GNSS location fix was received.

The live stock Android tree contains the Samsung fingerprint
HAL and service. The ARM64 HAL depends on libbauthserver,
which links libbauthtzcommon and then libMcClient. Linux
6.18 currently has no MobiCore device or TEE subsystem and
leaves the sensor SPI host disabled. The current libfprint
support list has no NAMSAN SPI entry. No authentication,
enrollment or biometric data access was attempted.

## 2026-11-30 — GNSS receiver failure and recovery on installed 6.18

Two short socket requests returned no NMEA. In a longer
failing session, the vendor engine held both hub FIFO ends
and the control FIFO before the HAL started. The engine
closed them about 29 seconds into the request and the
HAL stop returned -1. The location hub logged no GNSS
turn-on event for those requests. The startup pipe creation
delay alone does not account for the observed failure.
Restarting only the shared location hub restored NMEA on
the same boot and did not change the assistance cache.

Added a temporary failure exit for unexpected receiver engine
stops. systemd passes the originating status to a separate
recovery unit instance for each failed socket connection.
The shared five-minute cooldown keeps closely spaced failures
from repeatedly resetting the sensor hub.

Terminated only the vendor engine in a controlled GeoClue
socket test. The updated service reported status 75, systemd
started the recovery handler, and the hub PID changed. A
subsequent request received its first sentence after 28.75
seconds, read 344 checksum-valid NMEA records and stopped
with HAL result zero. The live cooldown check left the hub
and capture session running. IIO accelerometer, illuminance
and proximity values remained readable. Wi-Fi, GDM and
Bluetooth were active and the bottom speaker remained the
default audio route. No error-priority kernel entry was
recorded during the recovery check. Satellite positioning and
the underlying cause of all vendor-engine timeouts are still
unverified.

## 2026-11-30 — Native camera paths and reproducible image staging

The installed 6.18 device still had the standard V4L2
udev rule masked by a Samsung 4.4 bring-up precaution.
Removed that mask on the verified dual-camera BOOT.
Ubuntu assigned stable V4L2 by-path names for both CSIS
receivers and classified both devices as capture devices.

After a normal reboot, the full BOOT hash matched and
the two paths reappeared automatically. A front/rear/front
MMAP sequence through those paths validated 108 frames
and refused concurrent capture. Both GNOME Wayland
previews attached buffers. GDM and Wi-Fi remained active
and the bottom speaker remained selected. The kernel
error-priority journal was empty after the check.

Built a separate offline Ubuntu filesystem from a private
staging volume using the handset's matching release modules
and its verified C3 firmware. The real finalizer and e2fsck
passed. Verified both image checksums, then used debugfs
to read back the service, preview executable, desktop
launchers and firmware. The staged kmod index was 0644.
The handset's userdata and BOOT were not replaced with
this staging artifact. The image content and the retained
handset configuration have independent verification.

## 2026-11-30 — PipeWire camera integration and optical output

On the dual-camera 6.18 BOOT, WirePlumber 0.4's raw V4L2
nodes failed format negotiation. The new services negotiated
YUY2 at 640×360 front and 640×480 rear with a stock
GStreamer PipeWire client. Their systemd user services started
after a normal Ubuntu reboot. The full BOOT hash matched.
The camera device returned to runtime suspend after each client
closed. The same ALSA bottom speaker and internal capture nodes
remained selected. The reboot's error-priority kernel log was empty.

The front source delivered 12 frames with luma spanning 22–118
in that test. The rear delivered buffers but the luma was fixed at
16, including during a brief level-1 torch check that restored level
0. Direct GStreamer V4L2 conversion produced the same result. The
sampled rear raw 10-bit values were 0–2, compared with 1–361 on
the front. The current evidence narrows the rear issue to the input
or sensor image path. Rear optical operation remains unqualified.

With the standard camera role present, the Ubuntu desktop
portal reported IsCameraPresent=true. An earlier permission
request did not return a consent result, so sandboxed app
streaming is still unverified. No permissions were changed.
Compiled the provider on ARM64 with warnings treated as
errors and used the offline finalizer's hardware stager to
read back the binary and both session service symlinks.

## 2026-11-30 — Rear C3 output-path comparison

The Samsung 33000 µs initial exposure converted to 0x061e for
the verified Set B mode. Readback matched. The stock unity
analog and digital gain values already matched on the handset.
Initial exposure, rewriting unity gain, applying C3 mode 7, and
adding the matching C3 master initialization did not produce
useful rear luma. Each experiment returned to its verified
baseline module before testing the next difference.

Selecting raw Bayer output with the Samsung C3 debug-output
control changed rear RAW10 samples from 0–2 to 60–66. The
regular PipeWire client then read rear YUY2 luma spanning
28–29, compared with fixed luma 16 previously. The final
driver limits this selection to the rear V4L2 stream and verifies
readback before enabling the stream. The 33000 µs exposure did
not add useful contrast with the raw path, so it was reverted.
The automated torch checks restored level 0 and did not show a
clear optical response. A known lit scene is still needed before
qualifying rear optical capture.

The ARM64 replacement built with W=1 and was staged with the
PipeWire provider in an offline Ubuntu rootfs. The installed
handset preserved the full BOOT hash. On the same boot, the
kernel logged s2idle entry and RTC wake IRQ 48 about 22 seconds
later. Both cameras streamed after resume and released the
CAM0 runtime power reference. Wi-Fi reconnected. The kernel
reported one scan suppression during Wi-Fi recovery.

## 2026-11-30 — Board Wi-Fi firmware resolution and resume

The brcmfmac board-name lookup previously failed before falling
back to the same board's verified B0 image. The native rootfs
stager and the handset provisioner now resolve the device-tree
name to the verified firmware, NVRAM and CLM files. No firmware
contents changed. After normal reboot and RTC-woken s2idle,
firmware FWID 01-84d145b5 was active and the board-name lookup
failure was absent. The Ubuntu Noble index downloaded with
HTTP 200 over the Wi-Fi interface before and after resume.

The optional TXCAP lookup still reports ENOENT. The stock
inventory has no matching blob. Scan suppression status 4
corresponds to the brcmfmac DHCP critical-protocol guard.
NetworkManager began DHCP 2.24 seconds before the resume
scan message and recorded a lease within 0.22 seconds of it.
The WLAN remained connected. The driver guard was retained.

### Retained Ubuntu hardware paths after the camera and Wi-Fi changes

The Wayland session reported Mali-G71 Panfrost and a connected
DSI panel. The existing PipeWire test completed silent playback
with simultaneous microphone capture. It discarded the capture
samples. BlueZ discovery received 24 live LE reports and ended
normally. Classic discovery started and stopped without a live
peer report. The NFC controller accepted discovery and powered
down in 24 ms. These discovery checks do not qualify a paired
peripheral or tag.

SensorProxy reported the accelerometer and ambient-light sensor,
and the standard GeoClue account could read the compass
capability. The kernel provided the gyroscope, magnetometer,
pressure and step IIO devices. The stationary step endpoint
returned zero after an initial EAGAIN. The removable MMC host
reported no enumerated card, and USB power was online while
wireless power was offline at this checkpoint.

## 2026-11-30 — Front active-image area versus embedded rows

An on-device CFA histogram and full-raster check localized every
front sample above 80 to the top border, outside the central array.
In two complete frames, the first four rows contained 6517 outliers
below 50 or above 80. The remaining 918 rows contained none and
were close to Bayer code 64. The Samsung VCI table also separates
the sensor's embedded data from its RAW10 image. The brighter
numbers in the earlier front-frame summary included non-image
rows and do not qualify front optical capture.

The receiver now keeps the 922-row DMA extent and returns only
the last 918 rows for the front V4L2 image. The Bayer parity is
preserved by removing an even number of complete rows. On the
retained handset, standard V4L2 reported 3264 bytes per line and
2996352 bytes per frame at 1632×918, with no prior border outliers.
Rear remained 2016×1512. Both devices delivered 12 frames each
through the regular Ubuntu PipeWire session and returned CAM0 to
runtime suspend after close. The full BOOT hash matched and Wi-Fi
and the default lower-speaker route remained available.

The streaming receiver built with W=1 against the matching
ARM64 kernel configuration. Ubuntu rootfs staging read back the
replacement receiver, updated front preview and ARM64 provider.
Both active images were near the black floor in the available
scene, including the bounded rear torch test. Optical contrast is
still unqualified for both cameras.

A separate RTC-woken s2idle pass on the retained cropped receiver
logged suspend entry and exit on the same boot. Both PipeWire
cameras delivered another 12 frames and returned CAM0 to runtime
suspend after close. The GNOME Wayland session still reported
Mali-G71 Panfrost on the connected DSI panel. Simultaneous silent
ALSA/PipeWire playback and microphone capture also passed.

## 2026-11-30 — MicroSD dual clock-gate and pad readback

Samsung also clears the controller's generic CLKENA low-power
bit at identification rates. The earlier test only cleared the
Exynos HWACG bit. An isolated ARM64 module trial matched both
conditions at 392.8 and 297.4 kHz, with PWREN=1, CLKENA=1
and HWACG=0. CMD0 completed. CMD8 and CMD55 again returned
ETIMEDOUT with response timeout status 0x100. No MMC media
device enumerated.

A second read-only trial sampled the pad registers during the
same requests. The six GPJ0 pins were set to function 2, with
pull mode 0 and drive values 2 for CLK and 1 for CMD/DAT.
These match the Korean revision 10 Samsung pin groups. GPB1-1
reported the VCC enable latch high, and GPA1-5 read low, the
revision 10 tray-present level. The controller's response timeout
field was 0xff and CLKSEL64 read 0x03020000. These checks
do not measure voltage at the card contacts or prove that media
is present and electrically responding.

Both trials restored the original module files. After a clean
Ubuntu reboot, verified their readbacks, the unchanged full
BOOT hash, disabled tracing, the registered MMC host, UDisks2,
Wi-Fi and the default MAX98506 output. No temporary module
options remained. A known-good inserted card is needed to
distinguish media and socket faults from remaining signaling
issues and qualify Ubuntu filesystem operations.

## 2026-11-30 — OLED backlight packaging and stock GNOME controls

The installed Ubuntu image already starts the native backlight
service before the display manager. The mainline image builder
previously imported the kernel modules without staging that
service. It now checks the panel module release and registration
parameters, resolves the dependency chain with kmod, and installs
the service under graphical.target. Module trees without this
driver still build without it. The offline Ubuntu unit verifier
passed against the actual device module set and the packaged
backlight core was included in the module dependency chain.

Temporarily ran Ubuntu's packaged GNOME power service on the
installed handset. Its standard brightness requests of 30 and 36
percent produced native actual_brightness readbacks of 78 and 93.
The standard ambient setting toggled and SensorProxy reported an
ambient-light sensor. Restored the live handset's previous power
service and ambient setting and verified Wi-Fi, the default bottom
speaker, and the unchanged BOOT hash. This run does not verify
the packaged daemon's automatic response to a controlled change
in external illumination.

The complete offline finalizer passed e2fsck and SHA-256 checks
on the generated ext4 image. Readback from the image matched the
backlight unit byte for byte and confirmed its graphical.target
symlink. The new image was not flashed to the test handset.

## 2026-11-30 — GNSS recovery and Wi-Fi assistance freshness

A 165-second standard Ubuntu GeoClue request first received the
coarse network estimate. The vendor engine then exited with no
NMEA even though UTC, coarse position and 119431 bytes of XTRA
data were accepted. Systemd ran the rate-limited recovery and
GeoClue opened a second acquisition. That run stopped cleanly,
with 894 checksum-valid NMEA reports and zero satellite reports
or location callbacks. GeoClue kept returning a 25 km estimate.

The board's GNSS enable pin stayed high after acquisition. A
separate idle power-release experiment did not restore NMEA on
the next request, so no automatic GPIO power-off was installed.
This does not qualify GNSS idle power management.

The old network helper selected nine Wi-Fi candidates when all
queried observations were stale or had no useful timestamp.
The replacement uses NetworkManager's boot-time LastSeen values
and only includes observations from the last two minutes. A
handset scan finished after 3.47 seconds. With the new bounded
scan window the assistance unit submitted two recent candidates
and produced a fresh, private 25 km uncertainty estimate. No
coordinates, Wi-Fi names or addresses were recorded. If the
user disables Location Services during a scan, the updated
helper drops the cached seed and skips the network request.

The helper and socket staged successfully in the offline mainline
image with the same ARM64 GNSS client as the handset. Satellite
reception, a GNSS position fix and assisted time to first fix
remain unqualified.

After installing the final helper, a first direct receiver request
still reproduced the vendor engine exit. The recovery handler ran
and the following request received its first NMEA sentence after
33.99 seconds and 299 checksummed sentences in total. The HAL
stopped cleanly and reported zero satellite or location callbacks.
The hub remained ready and the BOOT hash and default bottom
speaker routing matched the pre-test state.


## 2026-11-30 — NFC application API and charging status

Built the pinned neard 0.20 source on Ubuntu ARM64. All three
upstream test programs passed. The offline Ubuntu image builder
verified the executable in its chroot, finalized the ext4 image
and ran e2fsck. Readback confirmed the daemon, D-Bus activation
and default power-off configuration.

On the live SM-G955N running 6.18.0-g955n-usb-r100-vpn2, the
ordinary Ubuntu account activated org.neard on the system bus
and discovered /org/neard/nfc0. It powered on the adapter,
started initiator discovery, stopped discovery and powered off.
The nobody account was denied access. The kernel had already
passed the same control sequence through NFC generic netlink.

Repeated the full D-Bus sequence after the kernel logged s2idle
entry, an approximately 23-second interval and RTC wake IRQ 48.
The boot ID and full BOOT hash matched. USB serial and Wi-Fi
were available again, and the default PipeWire sink remained
the MAX98506 bottom speaker. The post-resume log also contained
the existing Wi-Fi TXCAP warning and one STMFTS status message.

UPower reported wired input online, Qi input offline, and the
battery at 99 percent and 0 W in the discharging state.
Physical NFC tag reads and writes, Qi charging and positive
wired charging current remain unverified.


## 2026-11-30 — STMFTS counted FIFO parsing

The Samsung FTS8CD56 driver reads the reported number of records
from the controller. The 6.18 parser stopped at a ready, status
or debug event, dropping subsequent records in the buffer. The
Samsung source continues through its counted FIFO after these
records. The new parser preserves that behavior for FTS8CD56 and
retains the empty-record terminator.

A C test executed the patched parser with ready, debug, press,
status, motion and release records in one batch. Both command
completions and all three contact reports passed. The generic
STMFTS path and empty-record behavior also passed. The Linux
6.18 ARM64 driver object built with W=1. Physical touch after
boot and suspend still needs validation on the rebuilt BOOT.
The controller error payload observed in the earlier resume
log remains unresolved.


### Retained touch FIFO BOOT and rear-camera regression check

The first full build matched the running kernel release, configuration
and exported module symbols. Its initial touchscreen and s2idle
checks passed, but the rear camera timed out on global setfile
transaction 13. The cached kernel tree omitted the built-in 16-byte
camera HSI2C variant. The same device tree used the generic fallback
on that build. This demonstrated why the module symbol list alone
cannot verify that the build retains the active device drivers.

The second build applied the camera HSI2C and short-PIO SPI proposals
alongside the touch FIFO and fuel-gauge fixes. Its built-in Samsung
compatible strings include all of those in the previous working
Image, including the 16-byte camera variant. The embedded board DT,
initramfs and outer Samsung DT matched the previous working BOOT.
Verified fresh backups, protected partitions and full BOOT readback
through automatic TWRP transitions.

The retained kernel booted Ubuntu Wayland, registered the STMFTS
touchscreen and returned to the same boot after 22.65 seconds in
s2idle. The check resolves the RTC IRQ number from its handler name
and the live IRQ table because Linux may assign a different IRQ
number after rebuilding the kernel. USB serial, Wi-Fi reconnection
and NFC initiator discovery worked after resume. The temporary
return timer was removed and a full verified BOOT backup saved.

Ordinary PipeWire camera clients received 12 front and 12 rear
YUY2 frames after resume. An additional rear/front/rear sequence
received 12 frames per open. CAM0 returned to runtime suspend once
the last client closed, and no setfile timeout recurred. GNOME
Wayland reported Mali-G71 Panfrost on the connected DSI output.
Simultaneous PipeWire silent playback and microphone capture also
completed with the default MAX98506 bottom output and no saved
capture samples. The known Wi-Fi scan suppression and optional
TXCAP messages remained. The STMFTS error payload still needs
decoding. Physical touch login and rear optical quality still
need a handset trial with a user and a known lit scene respectively.

### Suspend depth and RTC accounting

An RTC-woken s2idle interval appeared in the kernel journal while
the difference between CLOCK_BOOTTIME and CLOCK_MONOTONIC stayed
unchanged. The registered RTC reported matching UTC time and
Ubuntu reported NTP synchronized. The retained configuration has
CPU Idle, CPUFreq and RTC_HCTOSYS disabled. The standard RTC
class suspend/resume timekeeping callbacks build when RTC_HCTOSYS
is enabled on rtc0. That setting was not installed. Samsung's
C2 path prepares the per-CPU PMU state before entering firmware
and separately checks cluster and system idle prerequisites.
The s2idle result qualifies wake and device recovery. Deep CPU
power gating and frequency scaling still need qualification.


## 2026-11-30 — ACPM firmware and verified CPU frequency transition

The live 6.18 BOOT showed Samsung boot plug-in 2 attached and DVFS
plug-in 3 detached. Both descriptors name the same 23,552-byte SRAM
slot. The original SM-G955N kernel records detaching plug-in 2 and
attaching plug-in 3. The locally retained Samsung firmware matched
the size and reviewed SHA-256. The read-only test checked the
framework channel layout and the firmware before any plug-in change.

The ARM64 trial module built with W=1. Using polling channel 4 it
detached plug-in 2, copied the checked firmware, and attached
plug-in 3. Both acknowledgement sequences and attachment flags
matched. The firmware table contained 18 big-cluster entries
(741–2808 MHz) and 12 little-cluster entries (455–2002 MHz).
A live read verified that only the intended plug-in attachment flags
changed. The separate level-setting transport is polling channel 0
from the stock clock-controller node. Stock channel 5 is the
memory-frequency notification path.

The FREQ_GET response did not supply a valid rate. Reading the
stable local PLL, mux and divider directly measured 1066 MHz on
the big cluster and 1053 MHz on the little cluster. The trial used
the stock FREQ_REQ on channel 0 to request 949 MHz on the little
cluster. CMU readback measured 949 MHz and verified the restoration
to 1053 MHz. Both entries use the same Samsung minimum MIF
constraint. This was an explicit two-point trial.

With the ACPM plug-in attached, the handset retained PMIC readback,
Wi-Fi, Wayland Panfrost, front and rear PipeWire camera streams and
simultaneous silent audio playback and microphone capture. A timed
normal reboot returned to the same full BOOT hash. No vendor
firmware or trial kernel module was installed persistently. The
retained configuration still has CPUFreq disabled. Full CPUFreq
policies and governor operation, thermal cooling and deeper CPU
idle remain open.


### Native Ubuntu CPUFreq userspace policy

The CPUFreq trial kernel retained the working hardware DT, initramfs,
kernel release, Samsung device compatible strings and all exported
symbols from the previous configuration. Its Linux CPUFreq core uses
the userspace governor for this trial. The driver module built with
W=1 against the exact trial build.

On the SM-G955N the g955n-acpm driver published policy0 for CPUs 0–3
and presented 949000 and 1053000 kHz. Two round trips were issued
through sysfs scaling_setspeed. The independent cpuinfo_cur_freq
readback matched every request. Starting from 949 MHz, the driver
restored 1053 MHz on suspend. The RTC woke the same boot after
21.70 seconds and sysfs verified another round trip. Wi-Fi,
Wayland Panfrost, both PipeWire camera sources, simultaneous
PipeWire playback and capture, and NFC polling passed after resume.

This qualifies the two tested points within one shared CPU policy.
Autonomous governor behavior, thermal control, wider operating
points, big-cluster control and deep CPU idle remain open.

### USERDATA ext4 offline repair

On the SM-G955N, the unmounted USERDATA partition failed a read-only
e2fsck check with status 4. It reported invalid orphan metadata and
allocation bitmap inconsistencies. An allocated-block e2image backup
was checksummed and restored to a private sparse copy. The copy required
a repair and subsequently passed a read-only check with status 0.

The live partition produced the same error signatures before the offline
repair. The repair applied filesystem fixes and retained an undo file
outside Git. The next unmounted read-only check returned 0. Ubuntu
reached its normal boot, reported a clean USERDATA superblock and zero
recorded ext4 errors, and showed no ext4 orphan or error messages for
that boot. Wi-Fi and GDM were running, the Mali render node was present,
and the lower speaker remained the default route.

A complete 40 MiB BOOT readback matched the validated CPUFreq-capable
image. No experimental ACPM plug-in activation or CPUFreq policy is
installed at startup.

### Native Exynos8895 temperature readings

On the running SM-G955N, a read-only survey found the CPU and GPU/ISP TMU
register blocks enabled. The nine calibrated channels returned live
temperatures. The driver claims each register range once and exposes
labeled readings through the Linux hwmon ABI. It does not write sensor
configuration, thresholds, interrupt state or calibration.

The hwmon trial preserved the previous kernel's 10,406 exported symbols,
release string, DT and initramfs. It was installed via verified recovery
using a full backup of the previous working BOOT. The module compiled
with W=1. The desktop account read all nine values both through sysfs
and with Ubuntu `sensors` before and after a 21.35-second RTC-woken
s2idle on the same boot. GDM and Wi-Fi were available after resume.
The installed module then loaded automatically on an ordinary reboot.
All nine values were available again, GDM and Wi-Fi returned, and the
Panfrost render node was present. The trial recovery timer was removed.

This validates temperature measurement. Thermal trips and cooling policy
remain open. The resume journal still included an FTS controller event and
a BCM4361 optional transmit-capability blob lookup returning ENOENT.

### Both Exynos8895 CPU clusters through CPUFreq

The SM-G955N resumed normal Ubuntu operation after a diagnostic read of an
unlisted memory-clock register offset caused a synchronous external abort.
The corrected survey used only offsets from Samsung's CAL register table.
Two surveys showed the stable local DDRPHY2X PLL path on all four
channels, each with a 3588 MHz PLL, corresponding to the 1794 MHz MIF
rate previously reported by the Samsung kernel. The driver now reads
only the PLL and DDRPHY2X mux and requires that baseline for big-cluster
registration and transitions. Samsung's 1066 and 962 MHz CPU points
require at least 845 and 676 MHz MIF, respectively.

On the retained hwmon image, the module compiled with W=1 and registered
policy0 on CPUs 0–3 and policy4 on CPUs 4–7. Both retained userspace as
the governor. Two rounds of concurrent requests moved the little cluster
between 949 and 1053 MHz and the big cluster between 962 and 1066 MHz.
An independent CMU read matched each request. With both at the lower
point before suspend, an RTC alarm woke the same boot after 20.44 seconds.
Both were then at the upper point and accepted a further round trip.
Wi-Fi was connected, GDM was active, all nine hwmon values were readable,
and simultaneous silent PipeWire playback to the bottom speaker route
and microphone capture completed.

The test removed its temporary firmware file immediately after loading
the module. Firmware caching during suspend consequently logged a
missing-file message. The tested firmware remained active across resume
and served both clusters. This was an explicit two-point trial for each
cluster. Automatic frequency selection, temperature-dependent cooling
and wider tables remain open.

### Automatic CPU frequency and CPU thermal control

The earlier CPUFreq trial verified the two hardware domain clocks.
Inspection of the running kernel exposed an error in the first trial's
logical CPU masks. The CPU DT nodes and MIDR reported A53 CPUs 0, 3, 4,
and 5 and Mongoose CPUs 1, 2, 6, and 7. The corrected driver assigned
the actual clusters to policy0 and policy1 respectively. The first
thermal candidate also used the wrong address cell count under soc@0.
Both issues were corrected and the working BOOT was restored before
installing the revised image through verified recovery.

The revised image preserved the previous hardware DT properties, kernel
release, initramfs, and all 10,418 previous exported symbols. DT changes
were confined to the TMU resources, CPU cooling declarations and thermal
zones. Both updated drivers built with W=1. Linux bound the 76°C A53
zone to the A53 cooling device and the 83°C Mongoose zone to the
Mongoose cooling device.

Schedutil moved each cluster between its two verified frequencies under
idle and pinned workloads. A temporary lower trip activated cooling
against the actual sensed temperature. With load still running, both
thermal cooling devices entered state 1 and the independent CMU clocks
settled at 949 MHz for the A53 and 962 MHz for the Mongoose. The revision
10 thresholds were restored, the workload was stopped for the temperature
to fall, and both devices returned to state 0. Load then reached the
upper clock again on each policy.

After an ordinary reboot the installed modules and boot service started
both schedutil policies and bound both thermal zones without a manual
command. Ubuntu showed nine hwmon temperatures, the Panfrost render node,
Wi-Fi, GDM and the bottom speaker as the default audio route. Samsung's
ACPM firmware was obtained from the device's reference source and
verified before provisioning it locally. The trial recovery timer was
removed after checks passed.

Both schedutil policies and CPU thermal zones survived 21.45 seconds of
RTC-woken s2idle on the same boot. USB SSH briefly timed out before
returning, and Wi-Fi reconnected. The kernel recorded no missing ACPM
firmware message. The FTS event and optional BCM4361 TXCAP lookup
remain visible. Silent playback to the default bottom speaker route
overlapped with 133,120 captured microphone frames. The complete
BOOT readback matched the verified image after reboot and suspend.

### Same-slot Samsung recovery comparison and boot follow-up

The running Ubuntu 6.18 image exposed mmc0 and UDisks2. It tried
392.836 and 297.433 kHz at the first identification rates but
registered no MMC card or removable block device. Without changing
the physical tray or media, the installed Samsung 4.4.111-based
TWRP also registered mmc0 on the same 0x11500000 controller.
It reported card insertion, tried 390.625 and 297.619 kHz, and
exposed no MMC card or block device. The Samsung sdcard status
reported Remove. The comparison does not establish whether a
known-good card is present in the tray or distinguish an
unresponsive card from a contact or slot fault.

The BOOT partition matched the retained Linux 6.18 image in
recovery. A normal recovery exit returned the USB ACM and ECM
descriptors. The Mac did not receive a serial response or an active
ECM link. DHCP and a temporary host address did not restore USB
SSH, and the known Wi-Fi and Tailscale paths did not respond.
Normal Ubuntu startup and its cause of failure remain unverified
for that boot. No BOOT write was made during the comparison.

The revised ACPM loader rejects unsupported CPU boot clocks before
issuing the plug-in change. The boot unit is started by a timer
after multi-user startup and has a 20-second activation deadline.
The module built with W=1 against the retained kernel build.
Ubuntu 24.04 systemd-analyze verified the service and timer definitions.
This revision was not deployed while the handset was unreachable.

### Boot checkpoints and paired recovery candidates

The retained 6.18 BOOT enables both the Panfrost draw/readback probe
and the UFS direct-read probe on every desktop boot. A stock-recovery
exit still exposed the diagnostic USB descriptors but gave no serial
response, active Ethernet link, Wi-Fi SSH, Tailscale SSH or readable
TWRP ADB session. The exact stopping point remains unverified.

Prepared a normal BOOT candidate that skips the two probes while
retaining the UFS HS driver, framebuffer and GPU configuration.
The comparison candidate adds only a systemd mask for automatic
CPUFreq activation. Both images reuse the exact retained kernel and
preserve the original DT properties outside the selected cmdline
changes, the case-specific outer DT and the unchanged initramfs
entries. Both use the same updated initramfs scripts. The scripts
record early boot milestones and the first Ubuntu service states
in the existing pmsg region. The recovery parser handles an
incomplete ring record and ignores service states before the most
recent initramfs entry marker.

Both BOOT images passed the offline packaging and CAM0 ownership
checks. The trace reader, BOOT guards and restore tests passed.
Neither image was installed during this turn.

### Recovery readiness after host-side USB re-enumeration

Mac IOKit identified the exact SM-G955N diagnostic gadget by its
serial and USB descriptors. A normal, non-seizing USB open and a
re-enumeration request succeeded on the Mac. The old USB instances
were removed, and the SM-G955N did not return as the diagnostic gadget
or TWRP during the observation. USB SSH and the previously confirmed
network routes were unavailable. No phone partition was written.

The local 40 MiB BOOT backups for the prior hwmon baseline and the
last-installed CPU thermal image each matched their verified
manifest and reference image. This confirms the available restore
bytes, while current recovery and a fresh live BOOT hash remain
unverified. The two boot checkpoint candidates also passed the
normal format and image checksum checks.

The BOOT tool's read-only preflight was tested against a synthetic
recovery endpoint. A valid fixture performs only recovery identity,
partition digest and size queries. A changed EFS digest is rejected.
Neither path uploads an image, writes a device partition or creates
a flash receipt, and the existing flash and restore preflights remain
in force for actual trials.

### Recovered DPU1 panic and normal desktop BOOT

Verified SM-G955N TWRP returned after the owner entered recovery.
It exposed a separate 8,132-byte crash record even though the
previous pmsg and console records were unavailable. The 6.18 panic
record shows UFS root mounting, Panfrost EGL setup and the linear
DMA-BUF probe, followed by DECON joining the IOMMU group. DPU1
reported a READ PTW fault at 0xcc6ac5c0 inside the firmware
framebuffer IOVA, then the kernel panicked. The record has some
damaged characters but the fault address and panic are legible.
It does not determine why DPU1 could not walk the page table.

A fresh recovery backup and read-only preflight matched the
installed full BOOT and protected partitions. The normal candidate
removed the pre-boot Panfrost and UFS benchmark flags while
retaining UFS HS, DECON, DPU1 translation, Panfrost and Wayland.
The write was BOOT-only and verified in recovery. On that BOOT,
GDM, Wi-Fi, the DPU1 and DECON runtime devices, the connected DSI
output and the Panfrost render node were available. The scoped boot
check found no repeat DPU1 fault or kernel panic.

Installed the previously compiled CPU clock guard, preserved the
earlier files, and switched automatic activation to the timer.
The subsequent ordinary reboot reached GDM and the timer started
both schedutil policies. A 21.03-second RTC-woken s2idle returned
on the same boot with both CPU thermal zones, Wi-Fi and the
bottom speaker route. Simultaneous silent playback and microphone
capture completed with 132,096 frames captured. The fresh full
BOOT backup matched the readback. These boots qualify the current
configuration but do not prove that the underlying intermittent
DPU1 fault has been eliminated.

### Stock GNOME and native OLED brightness transitions

Built the revised DSIM module with the installed backlight-core
exports and W=1. Saved the previous module and GNOME drop-in,
installed the new module, and removed the experimental GNOME
power override. The preflight matched the full retained BOOT hash.
The module and display service loaded after an ordinary reboot.
The running power executable was Ubuntu's /usr/libexec/gsd-power.

The GNOME brightness D-Bus property moved the panel from level 103
to 166 through 115, 128, 140, 153 and 166. The return from 166
to 103 passed through 154, 141, 129, 116 and 103. At each step
the driver checked the calibrated panel registers. Both sequences
repeated after a 21.25-second RTC-woken s2idle on the same boot.
The packaged GNOME ambient toggle and the SensorProxy ambient
connection remained available. The test restored the original
brightness and toggle. Controlled external light response and
physical luminance remain unverified.

Wi-Fi was associated at 5745 MHz. An HTTPS GET of the Ubuntu Noble
InRelease file bound to wlp1s0 returned 200. The scan received 13
access points on 2.4 GHz and three on 5 GHz. The configured Wi-Fi
network was available on 5 GHz only during this check, leaving
2.4 GHz association and traffic verification open. The Mac's
CoreBluetooth test client remained unauthorized for peer traffic.

After resume the Panfrost render node and bottom-speaker default
route remained available. Concurrent silent playback and microphone
capture through PipeWire recorded 133,120 frames. The BOOT image
was unchanged by the backlight installation.


## 2026-11-30 — BOOT readback and FTS8CD56 event classification

After the owner reported TWRP, Mac USB enumeration showed the
SM-G955N Ubuntu diagnostic interface. SSH confirmed the handset
identity and running 6.18.0-g955n-usb-r100-vpn2. A read-only SHA-256
of the 40 MiB BOOT partition matched the retained working backup.
The archived console showed a restart and no kernel panic. The
current kernel journal showed an s2idle entry and exit separated
by 21.25 seconds and STMFTS warning records before and after it.
No partition or installed driver was changed in this check.

The Samsung FTS8CD56 driver uses the lower nibble only for packed
contact enter, motion and leave. It uses the entire byte for other
records. The existing 6.18 parser could report control records as
false errors or hover events. The legacy warning also omitted the
record ID and concatenated variable-width payload bytes. The
revised proposal applies Samsung's ID rule only to the FTS8CD56
variant and prints each byte of genuine controller error records.
The earlier warning alone cannot establish its original record ID.

Applied the driver hunk to the retained Linux 6.18 source and
compiled the patched parser in a C harness with warnings treated
as errors. A mixed FIFO retained wake/status completions and
contact enter/motion/release, kept unsupported control IDs out of
the hover and error handlers, and still reported genuine error
records. The generic STMFTS decoding and empty FIFO termination
also passed. The updated driver object cross-compiled for AArch64
with W=1. The running GNOME Wayland session still held a KMS card
and a render node, with PipeWire and WirePlumber active. Physical
touch after suspend with the updated driver remains unverified.


### Boot and suspend trial of the FTS8CD56 event decoder

Rebuilt the retained 6.18 source with only the STMFTS decoder changed.
The base Image matched the running BOOT, the kernel configuration
and exported symbol list matched, and the new package preserved the
embedded device tree, ramdisk and outer Samsung device tree. TWRP
recovery entered automatically, captured a fresh full BOOT backup,
and verified the trial BOOT readback and protected partitions.

Ubuntu started with STMFTS registered as a touchscreen. It resumed
into the same boot after 19.89 seconds of RTC-woken s2idle. After
resume, the DSI connector was connected, Wi-Fi fetched the Noble
InRelease over HTTPS, and both cameras delivered twelve nonempty
YUY2 frames each through PipeWire. Bottom-speaker playback of silence
and microphone capture ran together for 183296 captured frames.
The test used the ordinary session and discarded the sample data.
The trial timer was removed and the full retained BOOT readback
matched the recorded hash.

The new log captured the complete record 0f ba d0 00 c0 de 00 00 at
boot and after wake. Byte zero is the genuine controller error ID,
so correcting event classification does not resolve this warning.
Samsung uses B6 00 2C 48 for interrupt enable on this chip and
reissues SENSEON during reinitialization after reset. Either command
must be evaluated in the handset startup sequence before changing it.
The current kernel lacks I2C tracepoints. Physical touch and touch
login with the retained image require separate observation.

The checkpoint initially flagged one Broadcom flow-ring deletion
timeout before the suspend entry. Wi-Fi associated again and fetched
the InRelease after resume. Wi-Fi recovery on this run does not
qualify disappearance of the flow-ring timeout.


### FTS8CD56 runtime sleep opcode comparison

A temporary command trace on the unchanged driver recorded seven
successful I2C submissions of 0x90 or 0x91 and seven controller
errors during startup. Both directions produced the same record
0f ba d0 00 c0 de 00 00. The board's Samsung driver defines these
opcodes but does not submit them from its FTS8CD56 power sequence.
The trace also captured a separate, successful controller reset
and ID read at RTC wake.

The comparison kernel changes only the FTS8CD56 runtime callbacks.
Input open and close still use sensing commands. System suspend
and resume still use controller interrupt gating and rail/reset
sequencing. An extracted C callback test verified that the FTS8CD56
sends neither generic runtime opcode and that the generic variant
still sends both and propagates I2C errors.

Rebuilt ARM64 with the same kernel configuration and module ABI,
preserved the embedded device tree and initramfs, and applied the
new BOOT through verified automatic TWRP. Verified the published
proposal produces the exact trial driver source. The controller
reported no errors during Ubuntu startup or after 21.67 seconds of
RTC-woken s2idle. An ordinary evdev open and close transitioned
runtime PM from suspended to active and back three times without
producing the former error. No touch coordinates were collected.

After wake, Wi-Fi was associated, the DSI connector was connected,
NFC passed an ordinary-user discovery cycle and both cameras
delivered twelve YUY2 frames via the ordinary PipeWire session.
PipeWire and WirePlumber remained active, and PCM 0 was still
the default bottom speaker. The automatic return timer was removed
and the full retained BOOT was backed up and hash-verified. Physical
touch delivery to the login screen and to an existing consumer
across suspend remain unverified. The diagnostic build also showed
no SENSEON command during its same-boot hardware reset, so that
case should be checked with the input device already open before sleep.


### Restore FTS8CD56 sensing for an existing evdev user

The original system-resume sequence reset the FTS8CD56 and restored
the interrupt but did not restart sensing. Unlike a new open, an
existing consumer does not call the input-open callback after
resume. Samsung's reset path explicitly starts sensing again.
The shared sensing function now reapplies the active input's
sensing configuration before enabling the IRQ. The reset path
leaves the scanner inactive when the input was closed.

A C harness executed the changed callbacks. It verified that a
closed input does not start sensing, active input restores normal,
hover and key scanning in order, and a sensing failure is returned
without enabling the interrupt. The full ARM64 kernel preserved the
configuration, module ABI, embedded tree and ramdisk. The deployed
driver matched the published patch byte for byte.

A transient process opened the real evdev node without grabbing it
and held the same file descriptor until the kernel recorded
suspend exit. It checked the input device identity and runtime-PM
state with the original file descriptor. RTC-woken s2idle took
24.14 seconds on the preceding BOOT and 21.81 seconds on the changed
BOOT. The previous test confirms the kernel device identity can
survive even if scanning is not explicitly restored. The new build
completed the reset and sensing path without logging a controller
error. The test neither collected touch coordinates nor required
a synthetic input device.

The retained build passed connected DSI and Wi-Fi checks, unprivileged
NFC discovery, and both camera streams through PipeWire after wake.
The bottom speaker remained the default output. Automatic TWRP
entry, protected partition checks and full BOOT readback passed.
Physical taps and a full GNOME login using the touchscreen on this
build are still pending.


### Ubuntu audio profile switching and Voice resume on retained 6.18

The normal WirePlumber session enumerated Standard/HiFi, Voice and
Wired Headphones. The ALSA headphone jack control reported off and
WirePlumber marked Wired Headphones unavailable. Standard selected
PCM 0 for the bottom speaker and PCM 1 for the microphone. Voice
selected PCM 2 for the earpiece and kept PCM 1 for the microphone.
Both outputs share RDMA0, so they are tested in separate profiles.

The standard Ubuntu PipeWire tools and packaged ALSA plugin ran
simultaneous playback and capture in each profile. Both runs had
moving hardware pointers, zero hardware error growth, zero clipped
capture samples and no new audio/kernel fault. The capture contained
217376 frames with Voice and 220448 frames with Standard. The
internal microphone matched the Standard two-tone sequence. In Voice,
the scheduled frequencies showed peaks of 3.19 and 1.37 PCM counts,
below the physical detection threshold used by the test. No raw
microphone recording was retained.

With Voice selected before the RTC suspend, the same boot resumed
after 21.16 seconds. USB Ethernet initially timed out, then responded
on retry. Voice remained selected without reapplying it and completed
silent playback with simultaneous microphone capture of 183296
frames. Switching back to Standard briefly removed the default
PipeWire node while it was rebuilt. Verified the final HiFi profile,
PCM 0 output, PCM 1 input and original endpoint volumes. Current
receiver audibility and attached-headset input/output were not
qualified by this run.


### SM-G955N AK7371 lens control and optical torch trial

An ordinary PipeWire rear-camera client received YUY2 frames while
the LED class successfully read back torch settings 0, 1, 0, 3 and
0. This scene stayed at Y 28–29 throughout, so the test did not
verify illumination. The torch was confirmed off and CAM0 asleep
when the client closed. Only aggregate luma was kept.

The Korean Samsung DT places the AK7371 at 0x0c on HSI2C2 using
GPC2 pins 2 and 3. The Samsung lens driver's register definitions and
I2C operations supply the nine-bit position encoding, separate
register writes and sleep code. The trial binds the AF 2.8 V rail
and the shared OIS/AF bus pull-up supply. The probe checks the chip
ID before requesting an active or lens position write. The value
read from this handset still needs confirmation.

The arm64 lens and receiver modules built with W=1 against the
retained 6.18 configuration and exports. The trial DT added only
HSI2C2, the lens and the sensor's lens-focus reference. It retained
the sole CAM0 DMA owner, the previous kernel, initramfs and Samsung
outer DT. Verified automatic TWRP entry, backed up the previous camera
module and full BOOT, and verified the trial write and protected
partition hashes.

Ubuntu booted the trial and registered the HSI2C2 adapter and AK7371
I2C driver, but registering the rear receiver hit a NULL dereference
in media_create_ancillary_link. The receiver had registered a
v4l2_device without its media_device, so the sensor entity had no
graph owner when V4L2 linked its lens. The corrected receiver
initializes and registers the media device before async binding,
registers subdevice nodes, and links the sensor pad to the capture
node. The ordinary topology without a lens keeps its existing
video device path. The corrected receiver built with W=1 and has
not yet been installed on the handset.

A recovery reboot was requested from the trial. The Mac continued
to enumerate the G955N diagnostic USB gadget, but SSH refused and
the serial console did not respond. TWRP did not enumerate in the
rollback window and full BOOT restoration has not been verified.
Use the saved full BOOT and previous camera module after verifying
recovery identity. The physical actuator movement, autofocus
algorithm, flash strobe and optical illumination remain unqualified.


### Protect the AK7371 topology from the legacy CSIS receiver

The lens fragment only matches the lens-aware CSIS0 compatible.
A receiver module without media graph initialization cannot bind
that topology. BOOT preflight rejects an enabled rear lens with
the legacy compatible, including a legacy fallback after the new
compatible. BOOT preflight rejected the exact failing image and
accepted the guarded tree with one CAM0 DMA owner. The existing
ordinary rear compatible remains valid without a lens. The
guarded AArch64 receiver built with W=1.

The full retained BOOT backup matched the pretrial backup, and
each protected partition backup matched its recorded hash. The
USB diagnostic gadget was still present. The initramfs status
probe and SSH did not respond, and no TWRP ADB device appeared.
No new BOOT was written during this check.

The BOOT verifier scanned 213 locally retained Android boot images.
It accepted 211, rejected the one known legacy lens topology, and
rejected the separate known multiple-owner CAM0 image. The full
BOOT rollback suite also passed all seven tests.


### Recover the Ubuntu baseline and qualify the guarded AK7371 receiver

Reconnected to verified SM-G955N TWRP. EFS and PARAM already differed
from the original trial snapshot, so captured and verified fresh
protected partition backups. Restored only BOOT and verified that
the protected partitions matched the fresh snapshot after the write.
Restored the original camera receiver on disk, then rebooted because
this kernel does not implement module removal. GDM, the DSI connector,
Wi-Fi, PipeWire and the default PCM 0 bottom speaker returned.
Both cameras delivered twelve YUY2 frames through desktop PipeWire.

The guarded DT and corrected media graph booted without the earlier
NULL dereference. The AK7371 exposed focus_absolute 0 to 511 as a
V4L2 lens subdevice and accepted positions 120, 160 and 120. The
media controller showed the rear sensor, lens and immutable sensor
to capture link.

The first receiver module used a configuration without external VB2
support. The corrected build preserved dependency on the installed
videobuf2-common, videobuf2-v4l2 and videobuf2-vmalloc modules. The
lens-compatible match is now restricted to the streaming build.
With a lens subdevice in the graph, udev numbered the rear capture
link with index1. The PipeWire camera provider now resolves a
streaming V4L2 capture node by VIDIOC_QUERYCAP platform bus identity
on each capture start. Its Ubuntu build passed with -Werror.

After 18.79 seconds of RTC-woken s2idle on the same boot, both
PipeWire cameras delivered twelve YUY2 frames. The rear client
continued to receive frames while the lens accepted positions 120,
160 and 120. CAM0 returned to runtime suspend after each camera
closed. The journal showed no repeat of the lens-related fault
or I2C failure. Wi-Fi obtained HTTP 200 from the Noble archive,
the DSI connector and default bottom speaker remained available
and a simulated apt upgrade found no pending transactions.
No package upgrade was performed. Removed the timed trial return
and verified a complete 40 MiB backup of the retained BOOT.

Rear luma in this scene remained at 28–29. Successful focus commands
and capture establish the control path. Optical focus, automatic
focus, visible illumination, iris and flash strobe still require
their own tests.


### Sustained rear camera with manual focus and retained sensor services

Verified the retained BOOT hash and loaded receiver package against
the guarded-lens build. MEDIA_IOC_G_TOPOLOGY showed one enabled,
immutable ancillary link from the rear sensor entity to the lens
entity. A regular PipeWire client opened the rear camera and held
the same lens file descriptor through 160 YUY2 frames and 18
alternating focus commands. The run took 19.87 seconds. Its median
inter-frame interval was 124 ms and its largest interval 135 ms.
The original focus setpoint was restored before closing. CAM0
returned to runtime suspend and no relevant kernel errors were
logged during the run. Sampled luma remained at 28 to 29, so this
does not qualify optical focus. No image or video was saved.

On the same boot, Ubuntu SensorProxy exposed acceleration, ambient
light and proximity. Light was reported in lux and proximity was
far during the check. Orientation remained undefined in the
observed pose. Gyroscope and magnetometer raw samples returned
nonzero values, and the step, pressure and temperature attributes
were readable. This checks data interfaces. Physical rotation,
near/far transitions, walking counts and sensor calibration still
need their own measurements. Wi-Fi remained associated and PCM 0
was the default bottom speaker.


### BCM4773 assistance and GeoClue recovery on the retained lens BOOT

On the recovered Ubuntu desktop, the BCM4773 hub reported firmware
ready, the system clock was synchronized and the GNSS socket was
active. The first bounded client received no NMEA. The HAL accepted
UTC, the coarse estimate and the cached 119431-byte Broadcom XTRA
payload before its start call, but the vendor process exited during
acquisition. The configured GNSS recovery requested one hub restart.

The next ordinary GeoClue request returned a network accuracy
estimate of 25000 m. The HAL accepted XTRA again and stopped cleanly
after 335 checksum-valid NMEA records, with zero satellite reports
and zero fix callbacks. The USB SSH check timed out during that
request. USB and the configured VPN both answered on the same boot
afterward. No new s2idle entry was logged during these requests.

A separate client on the normal GNSS socket then received 83
checksum-valid records in 47.4 seconds, including GGA and RMC.
It observed no positive GGA fix, valid RMC fix or satellites in
use. No position coordinates or raw NMEA were recorded. Ubuntu
SensorProxy continued to expose accelerometer, light and proximity,
and the bottom speaker remained the default. The intermittent
initial vendor-engine exit and a true satellite fix remain open.
