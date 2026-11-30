#!/bin/busybox sh
# SPDX-License-Identifier: GPL-2.0-only
# SM-G955N Linux 6.18 embedded UFS bootstrap.
set -u
BB=/bin/busybox
export PATH=/bin:/sbin:/usr/bin:/usr/sbin
diag_pid=''
usb_handoff_done=''

log() {
    printf '%s\n' "$*"
    printf '<6>g955n-ufs: %s\n' "$*" > /dev/kmsg
}

boot_timing() {
    local uptime

    read -r uptime _ < /proc/uptime
    log "SM-G955N BOOT TIME $1 $uptime seconds"
    if [ -c /dev/pmsg0 ]; then
        printf 'G955N BOOT STAGE %s uptime=%s\n' "$1" "$uptime" > /dev/pmsg0 || true
    fi
}

log_g3d_snapshot() {
    local snapshot="/proc/device-tree/chosen/samsung,g955n-g3d-$1-snapshot"
    local value

    [ -r "$snapshot" ] || return 0
    value=$("$BB" od -An -v -tx1 "$snapshot" | "$BB" tr -d ' \n')
    case "$value" in
        *[!f]*)
            log "G3D $1: $2 (BE32) $value"
            ;;
        *)
            log "G3D $1: loader snapshot unavailable"
            ;;
    esac
}

stop() {
    log "$*"
    if [ -c /dev/pmsg0 ]; then
        printf 'G955N BOOT STOP %s\n' "$*" > /dev/pmsg0 || true
    fi
    if [ -r /proc/cmdline ] && [ -x /sbin/reboot-recovery ]; then
        case " $("$BB" cat /proc/cmdline) " in
            *" g955n.ufs_return=1 "*)
                if [ -n "$diag_pid" ]; then
                    log 'USB diagnostic window open for 40 seconds'
                    "$BB" sleep 40
                    usb_gadget_state | while IFS= read -r line; do log "USB: $line"; done
                fi
                log 'Returning to recovery'
                "$BB" sync
                /sbin/reboot-recovery
                log 'Recovery restart unavailable'
                ;;
        esac
    fi
    while :; do "$BB" sleep 3600; done
}

usb_diagnostics() {
    local cmd

    while [ ! -c /dev/ttyGS0 ]; do "$BB" sleep 1; done
    exec </dev/ttyGS0 >/dev/ttyGS0 2>&1
    while IFS= read -r cmd; do
        case "$cmd" in
            status)
                printf 'SM-G955N USB DIAG %s\n' "$("$BB" uname -r)"
                ;;
            rear-i2c)
                found=0
                for adapter in /sys/bus/platform/devices/10990000.i2c/i2c-*; do
                    [ -r "$adapter/name" ] || continue
                    printf 'SM-G955N REAR I2C %s %s\n' "${adapter##*/}" "$("$BB" cat "$adapter/name")"
                    found=1
                done
                [ "$found" -eq 1 ] || printf 'SM-G955N REAR I2C unavailable\n'
                ;;
            log)
                printf 'SM-G955N LOG BEGIN\n'
                "$BB" dmesg
                printf 'SM-G955N LOG END\n'
                ;;
            continue)
                if [ -e /run/g955n-usb-handoff.wait ]; then
                    "$BB" mv /run/g955n-usb-handoff.wait /run/g955n-usb-handoff.ready
                fi
                ;;
            recovery)
                printf 'SM-G955N RECOVERY REQUESTED\n'
                "$BB" sync
                /sbin/reboot-recovery
                ;;
        esac
    done
}

wait_for_usb_handoff() {
    local attempt=0
    local result=0

    case " $("$BB" cat /proc/cmdline) " in
        *" g955n.usb_handoff=1 "*)
            while [ ! -e /run/g955n-usb-handoff.ready ] && [ "$attempt" -lt 120 ]; do
                "$BB" sleep 0.1
                attempt=$((attempt + 1))
            done
            [ -e /run/g955n-usb-handoff.ready ] || result=1
            ;;
        *)
            "$BB" sleep 12
            ;;
    esac
    "$BB" rm -f /run/g955n-usb-handoff.wait /run/g955n-usb-handoff.ready
    return "$result"
}

usb_gadget_state() {
    local state_file
    for state_file in /sys/class/udc/*/state; do
        [ -r "$state_file" ] || continue
        printf 'gadget state: %s\n' "$("$BB" cat "$state_file")"
    done
    "$BB" grep -E 'dwc3|10c00000\.usb' /proc/interrupts || true
}

start_usb_gadget() {
    local udc='10c00000.usb' gadget='/sys/kernel/config/usb_gadget/g955n618'
    local attempt=0

    while [ ! -d "/sys/class/udc/$udc" ] && [ "$attempt" -lt 5 ]; do
        "$BB" sleep 1
        attempt=$((attempt + 1))
    done
    [ -d "/sys/class/udc/$udc" ] || return 1

    "$BB" mount -t configfs configfs /sys/kernel/config || return 1
    "$BB" mkdir "$gadget" || return 1
    printf '0x0525\n' > "$gadget/idVendor" &&
        printf '0xa4a7\n' > "$gadget/idProduct" &&
        "$BB" mkdir -p "$gadget/strings/0x409" "$gadget/configs/c.1" &&
        printf 'G955N618\n' > "$gadget/strings/0x409/serialnumber" &&
        printf 'SM-G955N Ubuntu diagnostic\n' > "$gadget/strings/0x409/product" &&
        "$BB" mkdir "$gadget/functions/acm.g955n" &&
        "$BB" ln -s "$gadget/functions/acm.g955n" "$gadget/configs/c.1/" || return 1

    case " $("$BB" cat /proc/cmdline) " in
        *" g955n.usb_ether=1 "*)
            if "$BB" mkdir "$gadget/functions/ecm.g955n" &&
                printf '%s\n' 02:55:00:00:00:02 > "$gadget/functions/ecm.g955n/dev_addr" &&
                printf '%s\n' 02:55:00:00:00:01 > "$gadget/functions/ecm.g955n/host_addr" &&
                "$BB" ln -s "$gadget/functions/ecm.g955n" "$gadget/configs/c.1/"; then
                if printf '%s\n' "$udc" > "$gadget/UDC"; then
                    log 'USB ACM and CDC Ethernet bound'
                    return 0
                fi
                "$BB" rm "$gadget/configs/c.1/ecm.g955n" || return 1
            fi
            if [ -d "$gadget/functions/ecm.g955n" ]; then
                "$BB" rmdir "$gadget/functions/ecm.g955n" || return 1
            fi
            log 'USB CDC Ethernet unavailable, trying ACM'
            ;;
    esac
    printf '%s\n' "$udc" > "$gadget/UDC"
}

prepare_ubuntu_services() {
    "$BB" mkdir -p /run/g955n-trial || return 1
    if [ -r /bin/g955n-pcie-wlan.ko ]; then
        "$BB" cp /bin/g955n-pcie-wlan.ko /run/g955n-trial/pcie-wlan.ko || return 1
    fi
    if [ -x /bin/g955n-kernel-evidence ] && [ -r /bin/g955n-kernel-evidence.service ]; then
        "$BB" cp /bin/g955n-kernel-evidence /run/g955n-trial/kernel-evidence || return 1
        "$BB" mkdir -p /run/systemd/system/g955n-kernel-evidence.service.d || return 1
        {
            printf '[Service]\nExecStart=\nExecStart=/run/g955n-trial/kernel-evidence\n'
            "$BB" sed -n '/^Type=/p; /^RuntimeMaxSec=/p' /bin/g955n-kernel-evidence.service
        } > /run/systemd/system/g955n-kernel-evidence.service.d/50-g955n-trial.conf || return 1
    fi
    case " $("$BB" cat /proc/cmdline) " in
        *" g955n.usb_login=1 "*)
            if [ -c /dev/ttyGS0 ] && [ -f /newroot/usr/lib/systemd/system/serial-getty@.service ]; then
                "$BB" mkdir -p /run/systemd/system/getty.target.wants || return 1
                "$BB" ln -s /usr/lib/systemd/system/serial-getty@.service \
                    /run/systemd/system/getty.target.wants/serial-getty@ttyGS0.service || return 1
            else
                log 'USB serial login unavailable'
            fi
            ;;
    esac
}

prepare_transport_evidence() {
    [ -c /dev/pmsg0 ] && [ -r /bin/g955n-transport-evidence ] || return 1
    "$BB" mkdir -p /run/g955n-trial /run/systemd/system/multi-user.target.wants || return 1
    "$BB" cp /bin/g955n-transport-evidence /run/g955n-trial/transport-evidence || return 1
    "$BB" cat > /run/systemd/system/g955n-transport-evidence.service <<'EOF' || return 1
[Unit]
Description=Record SM-G955N transport health in retained RAM

[Service]
ExecStart=/bin/sh /run/g955n-trial/transport-evidence
RuntimeMaxSec=320
EOF
    "$BB" ln -s ../g955n-transport-evidence.service \
        /run/systemd/system/multi-user.target.wants/g955n-transport-evidence.service
}

# Use standard GDM and Mutter configuration for the board graphics devices.
prepare_decon_wayland() {
    local rules=/run/udev/rules.d
    local node

    "$BB" chroot /newroot /usr/sbin/modprobe g955n-decon-handoff native_kms=1 ||
        return 1
    for node in /sys/bus/platform/devices/12860000.decon-handoff/drm/card[0-9]*; do
        [ -c "/dev/dri/${node##*/}" ] && break
    done
    [ -c "/dev/dri/${node##*/}" ] || return 1
    "$BB" mkdir -p "$rules" || return 1
    "$BB" cat > "$rules/71-g955n-kms.rules" <<'EOF'
SUBSYSTEM=="drm", ENV{DEVTYPE}=="drm_minor", KERNEL=="card[0-9]*", KERNELS=="cc000000.framebuffer", TAG+="mutter-device-ignore"
SUBSYSTEM=="drm", ENV{DEVTYPE}=="drm_minor", KERNEL=="card[0-9]*", KERNELS=="12860000.decon-handoff", TAG+="mutter-device-preferred-primary"
EOF
}
prepare_ubuntu_desktop() {
    local desktop=/run/g955n-mainline-desktop
    local units=/run/systemd/system/gdm.service.d
    local card=
    local node
    local wayland=false
    local session=ubuntu-xorg.desktop
    local mesa_options=
    local cmdline=" $("$BB" cat /proc/cmdline) "

    [ -c /dev/fb0 ] || {
        log 'Ubuntu desktop fallback unavailable: no framebuffer device'
        return 1
    }
    "$BB" mkdir -p "$desktop" "$units" || return 1
    case "$cmdline" in
        *" g955n.desktop_accel=1 "*)
            if [ -r /newroot/usr/lib/aarch64-linux-gnu/dri/exynos_dri.so ]; then
                for node in /sys/bus/platform/devices/13900000.gpu/drm/renderD*; do
                    [ -c "/dev/dri/${node##*/}" ] || continue
                    for node in /sys/bus/platform/devices/cc000000.framebuffer/drm/card[0-9]*; do
                        [ -c "/dev/dri/${node##*/}" ] || continue
                        card="/dev/dri/${node##*/}"
                        break
                    done
                    break
                done
            fi
            if [ -z "$card" ]; then
                log 'Panfrost Xorg prerequisites unavailable, using the framebuffer fallback'
            fi
            ;;
    esac
    case "$cmdline" in
        *" g955n.desktop_wayland=1 "*)
            if [ -n "$card" ] && prepare_decon_wayland; then
                wayland=true
                session=ubuntu.desktop
            else
                log 'DECON KMS unavailable, using the Xorg fallback'
            fi
            ;;
    esac
    "$BB" cat > "$desktop/gdm.conf" <<EOF || return 1
[daemon]
WaylandEnable=$wayland
AutomaticLoginEnable=false
DefaultSession=$session
EOF
    if [ -n "$card" ]; then
        # Match the canonical path of the DRM master fd supplied by logind.
        "$BB" cat > "$desktop/xorg.conf" <<EOF || return 1
Section "ServerFlags"
    Option "AutoAddGPU" "false"
    Option "AutoBindGPU" "false"
EndSection
Section "Device"
    Identifier "SM-G955N KMS"
    Driver "modesetting"
    Option "kmsdev" "$card"
    Option "AccelMethod" "glamor"
EndSection
Section "Screen"
    Identifier "SM-G955N screen"
    Device "SM-G955N KMS"
EndSection
EOF
        # Ubuntu Mesa's exynos kmsro entry pairs simpledrm with Panfrost.
        case "$cmdline" in
            *" g955n.panfrost_noafbc=1 "*) mesa_options=PAN_MESA_DEBUG=noafbc ;;
        esac
        {
            printf '[Service]\nEnvironment=MESA_LOADER_DRIVER_OVERRIDE=exynos\n'
            [ -z "$mesa_options" ] || printf 'Environment=%s\n' "$mesa_options"
        } > "$units/51-g955n-panfrost.conf" || return 1
        if [ "$wayland" = true ]; then
            # The independently started user systemd instance imports environment.d.
            "$BB" mkdir -p /run/environment.d || return 1
            {
                printf 'MESA_LOADER_DRIVER_OVERRIDE=exynos\n'
                [ -z "$mesa_options" ] || printf '%s\n' "$mesa_options"
            } > /run/environment.d/51-g955n-panfrost.conf || return 1
        fi
    else
        "$BB" cat > "$desktop/xorg.conf" <<'EOF' || return 1
Section "Device"
    Identifier "SM-G955N framebuffer"
    Driver "fbdev"
    Option "fbdev" "/dev/fb0"
    Option "ShadowFB" "true"
EndSection
Section "Screen"
    Identifier "SM-G955N screen"
    Device "SM-G955N framebuffer"
EndSection
EOF
    fi
    "$BB" cat > "$units/50-g955n-mainline-desktop.conf" <<'EOF' || return 1
[Service]
BindReadOnlyPaths=/run/g955n-mainline-desktop/gdm.conf:/etc/gdm3/custom.conf
BindReadOnlyPaths=/run/g955n-mainline-desktop/xorg.conf:/etc/X11/xorg.conf.d/10-g955n-fbdev.conf
BindReadOnlyPaths=-/usr/share/xsessions/ubuntu-xorg.desktop:/usr/share/xsessions/ubuntu-g955n.desktop
EOF
}

prepare_decon_suspend() {
    local work=/run/g955n-trial
    local units=/run/systemd/system/systemd-suspend.service.d

    "$BB" mkdir -p "$work" "$units" || return 1
    "$BB" cat > "$work/wlan-suspend" <<'EOF' || return 1
#!/bin/sh
set -eu
pci=0000:01:00.0
device=/sys/bus/pci/devices/$pci
driver=/sys/bus/pci/drivers/brcmfmac
marker=/run/g955n-trial/wlan-suspend.rebind

case "$1" in
    pre)
        [ -e "$device/driver" ] || exit 0
        [ "$(cat "$device/vendor")" = 0x14e4 ] &&
        [ "$(cat "$device/device")" = 0x441f ] &&
        [ "$(readlink -f "$device/driver")" = "$driver" ] || exit 1
        # BCM4361 firmware does not acknowledge the D3 mailbox request.
        touch "$marker"
        printf '%s' "$pci" > "$driver/unbind"
        ;;
    post)
        [ -f "$marker" ] || exit 0
        if [ ! -e "$device/driver" ]; then
            printf '%s' "$pci" > "$driver/bind"
        fi
        [ "$(readlink -f "$device/driver")" = "$driver" ] || exit 1
        rm -f "$marker"
        ;;
    *) exit 2 ;;
esac
EOF
    "$BB" cat > "$units/70-g955n-decon-suspend.conf" <<'EOF'
[Unit]
# Replace the downstream Samsung 4.4 device-tree conditions.
ConditionPathExists=
ConditionPathExists=/sys/bus/platform/devices/12860000.decon-handoff/drm
ConditionPathExists=/sys/power/state

[Service]
ExecStartPre=/bin/sh /run/g955n-trial/wlan-suspend pre
ExecStopPost=/bin/sh /run/g955n-trial/wlan-suspend post
EOF
}

prepare_ubuntu_trial_return() {
    "$BB" mkdir -p /run/systemd/system/timers.target.wants /run/g955n-trial || return 1
    "$BB" cat > /run/g955n-trial/check <<'EOF' || return 1
#!/bin/sh
state=$(systemctl is-system-running 2>/dev/null)
target=$(systemctl is-active multi-user.target 2>/dev/null)
root=$(findmnt -n -o SOURCE,OPTIONS /)
read -r uptime _ < /proc/uptime
if [ "$target" != active ] && [ "${uptime%%.*}" -lt 300 ]; then
    exit 0
fi
printf 'SM-G955N UBUNTU SYSTEMD state=%s multi-user=%s root=%s\n' "$state" "$target" "$root"
if [ -s /run/g955n-trial/usb-start.log ]; then
    cat /run/g955n-trial/usb-start.log
fi
if [ "$target" != active ]; then
    systemctl list-jobs --no-pager
else
    case " $(cat /proc/cmdline) " in
        *" g955n.netns_diag=1 "*)
            if timeout 20 systemd-run --quiet --wait --pipe --collect -p PrivateNetwork=yes \
                /bin/sh -c 'test "$(readlink /proc/self/ns/net)" != "$(readlink /proc/1/ns/net)" && ip link show dev lo >/dev/null'; then
                printf 'SM-G955N UBUNTU PRIVATE NETWORK OK\n'
            else
                printf 'SM-G955N UBUNTU PRIVATE NETWORK FAILED\n'
            fi
            ;;
    esac
fi

case " $(cat /proc/cmdline) " in
    *" g955n.hardware_diag=1 "*)
        for dev in /sys/bus/i2c/drivers/stmfts/*-0049; do
            [ -L "$dev" ] || continue
            printf 'SM-G955N TOUCH STMFTS chip=%s\n' "$(cat "$dev/chip_id")"
        done
        for input in /sys/class/input/event*; do
            [ -r "$input/device/name" ] || continue
            printf 'SM-G955N INPUT %s %s\n' "${input##*/}" "$(cat "$input/device/name")"
        done
        for dev in /sys/class/drm/card[0-9] /sys/class/drm/renderD*; do
            [ -L "$dev/device/driver" ] || continue
            driver=$(readlink "$dev/device/driver")
            printf 'SM-G955N DRM %s %s\n' "${dev##*/}" "${driver##*/}"
        done
        for dev in /sys/class/ieee80211/phy*; do
            [ -d "$dev" ] && printf 'SM-G955N WLAN %s\n' "${dev##*/}"
        done
        if [ -r /proc/asound/cards ]; then
            printf 'SM-G955N ALSA cards\n'
            cat /proc/asound/cards
        fi
        if [ -r /sys/power/state ]; then
            printf 'SM-G955N SLEEP %s\n' "$(cat /sys/power/state)"
        fi
        ;;
esac
exec systemctl reboot --reboot-argument=recovery
EOF
    "$BB" cat > /run/systemd/system/g955n-trial-return.service <<'EOF' || return 1
[Unit]
Description=Record SM-G955N Ubuntu trial and return to recovery

[Service]
Type=oneshot
ExecStart=/bin/sh /run/g955n-trial/check
StandardOutput=kmsg
StandardError=kmsg
EOF
    "$BB" cat > /run/systemd/system/g955n-trial-return.timer <<'EOF' || return 1
[Unit]
Description=Allow Ubuntu to reach multi-user before recovery

[Timer]
OnActiveSec=10s
OnUnitInactiveSec=10s
AccuracySec=1s
EOF
    "$BB" ln -s ../g955n-trial-return.timer /run/systemd/system/timers.target.wants/ || return 1
}

start_ufs_hs_module() {
    [ -r /bin/ufs-exynos.ko ] || stop 'UFS HS module unavailable'
    (
        boot_timing ufs-module-start
        if "$BB" insmod /bin/ufs-exynos.ko exynos8895_hs_trial=1; then
            boot_timing ufs-module-ready
        else
            log 'UFS HS module load failed'
            boot_timing ufs-module-failed
        fi
    ) &
}

partdev() {
    local entry path name found=''
    for entry in /sys/class/block/*/uevent; do
        path=$("$BB" readlink -f "$entry") || continue
        case "$path" in */11120000.ufs/*) ;; *) continue ;; esac
        "$BB" grep -qx "PARTNAME=$1" "$entry" || continue
        name=$("$BB" sed -n 's/^DEVNAME=//p' "$entry")
        [ -n "$name" ] && [ -b "/dev/$name" ] || continue
        [ -z "$found" ] || return 1
        found="/dev/$name"
    done
    [ -n "$found" ] || return 1
    printf '%s\n' "$found"
}

probe_panfrost_render() (
    local node driver render='' mounts='' dir output result

    for node in /sys/class/drm/renderD*; do
        driver=$("$BB" readlink "$node/device/driver") || continue
        [ "${driver##*/}" = panfrost ] || continue
        [ -c "/dev/dri/${node##*/}" ] || continue
        render="/dev/dri/${node##*/}"
        break
    done
    [ -n "$render" ] || { log 'Panfrost probe: no render node'; exit 1; }
    "$BB" cp /bin/g955n-panfrost-render /run/g955n-panfrost-render || exit 1
    trap 'for dir in $mounts; do "$BB" umount "/newroot/$dir"; done' EXIT
    for dir in dev proc sys run; do
        "$BB" mount --bind "/$dir" "/newroot/$dir" || exit 1
        mounts="$dir $mounts"
    done
    set -- /run/g955n-panfrost-render "$render"
    case " $("$BB" cat /proc/cmdline) " in
        *" g955n.panfrost_linear_dmabuf=1 "*) set -- "$@" --linear-dmabuf ;;
    esac
    if [ -x /bin/g955n-strace ]; then
        "$BB" cp /bin/g955n-strace /run/g955n-strace || exit 1
        set -- /run/g955n-strace --kill-on-exit -f -tt -T \
            -e trace=openat,mmap,ioctl,futex,poll,ppoll \
            -o /run/g955n-panfrost.strace "$@"
    fi
    result=0
    "$BB" timeout -s KILL 90 "$BB" chroot /newroot /usr/bin/env \
        MESA_SHADER_CACHE_DISABLE=true \
        __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/50_mesa.json \
        "$@" > /run/g955n-panfrost-render.log 2>&1 || result=$?
    while IFS= read -r output; do log "$output"; done < /run/g955n-panfrost-render.log
    if [ "$result" -ne 0 ]; then
        log "Panfrost probe exit status $result"
        if [ -s /run/g955n-panfrost.strace ]; then
            "$BB" tail -n 16 /run/g955n-panfrost.strace |
                while IFS= read -r output; do log "Panfrost trace: $output"; done
        fi
    fi
    return "$result"
)

"$BB" mount -t devtmpfs devtmpfs /dev || stop 'Missing devtmpfs'
"$BB" mount -t proc proc /proc || stop 'Missing procfs'
"$BB" mount -t sysfs sysfs /sys || stop 'Missing sysfs'
"$BB" mount -t tmpfs tmpfs /run || stop 'Missing /run'
[ "$("$BB" tr -d '\000' < /proc/device-tree/model)" = 'Samsung Galaxy S8+ (SM-G955N)' ] ||
    stop 'Unexpected board model'
log 'SM-G955N UFS INIT'
boot_timing initramfs
log_g3d_snapshot power 'BUCK6_CTRL OUT1 OUT2 LDO9_CTRL PMU_STATUS'
log_g3d_snapshot clock 'REF_MUX SWITCH_MUX PLL_CTRL PLL_OPTIONS BUSD_MUX BUSP_DIV AGPU_GATE'
case " $("$BB" cat /proc/cmdline) " in
    *" g955n.usb_diag=1 "*|*" g955n.usb_login=1 "*)
        if start_usb_gadget; then
            log 'USB ACM gadget bound'
            boot_timing usb-bound
            case " $("$BB" cat /proc/cmdline) " in
                *" g955n.usb_diag=1 "*)
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.usb_handoff=1 "*) : > /run/g955n-usb-handoff.wait ;;
                    esac
                    usb_diagnostics &
                    diag_pid=$!
                    ;;
            esac
        else
            log 'USB ACM gadget bind failed'
        fi
        "$BB" mkdir -p /run/g955n-trial
        {
            "$BB" dmesg | "$BB" grep -E 'dwc3|configfs|10e00000|ttyGS0' | "$BB" tail -n 12
            usb_gadget_state
        } > /run/g955n-trial/usb-start.log
        while IFS= read -r line; do log "USB: $line"; done < /run/g955n-trial/usb-start.log
        ;;
esac

case " $("$BB" cat /proc/cmdline) " in
    *" g955n.ufs_module_hs_trial=1 "*)
        [ -n "$diag_pid" ] || stop 'UFS module trial requires USB diagnostics'
        [ -e /run/g955n-usb-handoff.wait ] || [ -e /run/g955n-usb-handoff.ready ] ||
            stop 'UFS module trial requires USB handoff'
        wait_for_usb_handoff || stop 'UFS module trial did not receive host acknowledgement'
        usb_handoff_done=1
        start_ufs_hs_module
        ;;
    *" g955n.ufs_hs_boot=1 "*)
        start_ufs_hs_module
        ;;
esac

rootdev=''
attempt=0
while [ "$attempt" -lt 30 ]; do
    rootdev=$(partdev USERDATA) && break
    attempt=$((attempt + 1))
    "$BB" sleep 1
done
[ -n "$rootdev" ] || stop 'UFS USERDATA unavailable'
log 'UFS USERDATA found'
blk=$("$BB" basename "$rootdev")
sectors=$("$BB" cat "/sys/class/block/$blk/size")
[ "$sectors" -gt 0 ] || stop 'Invalid USERDATA capacity'
log "USERDATA capacity: $sectors sectors"
"$BB" mount -t ext4 -o ro,noload "$rootdev" /newroot ||
    stop 'Read-only ext4 mount failed'
[ "$("$BB" cat /newroot/etc/hostname)" = g955n-ubuntu ] ||
    stop 'Unexpected root filesystem'
[ -x /newroot/sbin/init ] || stop 'Ubuntu init missing'
log 'SM-G955N UFS UBUNTU ROOT OK (read-only)'
boot_timing root-verified

case " $("$BB" cat /proc/cmdline) " in
    *" g955n.ufs_read_diag=1 "*)
        boot_timing ufs-read-start
        if "$BB" timeout -s KILL 35 "$BB" dd if="$rootdev" of=/dev/null \
            bs=1M count=8 iflag=direct 2>/dev/null; then
            boot_timing ufs-read-8MiB-complete
        else
            log 'UFS direct read diagnostic failed'
        fi
        ;;
esac

case " $("$BB" cat /proc/cmdline) " in
    *" g955n.rear_camera_id=1 "*)
        # This probe only runs before a read-only trial returns to recovery.
        case " $("$BB" cat /proc/cmdline) " in
            *" g955n.ufs_boot=1 "*) stop 'Rear camera ID requires read-only trial' ;;
        esac
        [ -n "$diag_pid" ] || stop 'Rear camera ID requires USB diagnostics'
        [ "$("$BB" tr -d '\000' </proc/device-tree/soc@0/decon-handoff@12860000/status)" = disabled ] ||
            stop 'Rear camera ID requires DECON handoff disabled'
        case " $("$BB" cat /proc/cmdline) " in
            *" g955n.rear_camera_buffer=1 "*)
                if ! "$BB" insmod /bin/g955n-cam0-clock.ko; then
                    stop 'Rear camera CAM0 clock module load failed'
                fi
                if ! "$BB" insmod /bin/g955n-csis1-buffer-test.ko rear_geometry=1; then
                    stop 'Rear camera buffer module load failed'
                fi
                for attempt in 1 2 3 4 5; do
                    if "$BB" dmesg | "$BB" grep -q 'CAM0 translated and unmapped all .* 8 MiB rear camera buffer'; then
                        stop 'Read-only check complete'
                    fi
                    "$BB" sleep 0.2
                done
                stop 'Rear camera buffer mapping did not qualify'
                ;;
        esac
        log 'Starting rear camera sensor identification'
        case " $("$BB" cat /proc/cmdline) " in
            *" g955n.rear_camera_companion=1 "*)
                if [ -f /bin/spi-s3c64xx.ko ] && ! "$BB" insmod /bin/spi-s3c64xx.ko; then
                    stop 'Rear camera SPI controller module load failed'
                fi
                ;;
        esac
        case " $("$BB" cat /proc/cmdline) " in
            *" g955n.rear_camera_companion_fw=1 "*)
                if [ -f /bin/firmware_class.ko ] && ! "$BB" insmod /bin/firmware_class.ko; then
                    stop 'Rear camera firmware loader module load failed'
                fi
                ;;
        esac
        rear_link_pid=''
        for module in regmap-i2c g955n-s2mpb02-torch g955n-s5k2l2-readback; do
            case "$module: $("$BB" cat /proc/cmdline) " in
                g955n-s5k2l2-readback:*" g955n.rear_camera_link=1 "*)
                    set -- rear_link=1
                    rear_armed='CSIS0 armed with all virtual-channel DMA disabled'
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.rear_camera_capture=1 "*)
                            if ! "$BB" insmod /bin/g955n-cam0-clock.ko ||
                               ! "$BB" insmod /bin/g955n-csis1-buffer-test.ko; then
                                stop 'Rear camera DMA providers failed to load'
                            fi
                            set -- rear_capture=1
                            rear_armed='VC0 waiting for first CSI frame with DMA disabled'
                            ;;
                    esac
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.rear_camera_companion_link=1 "*) set -- "$@" rear_wait_firmware=1 ;;
                    esac
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.rear_camera_double_cam_bus=1 "*) set -- "$@" rear_double_bus=1 ;;
                    esac
                    "$BB" insmod /bin/g955n-csis1-link-test.ko "$@" >/run/g955n-rear-link.log 2>&1 &
                    rear_link_pid=$!
                    ready=no
                    for attempt in 1 2 3 4 5 6 7 8 9 10; do
                        if "$BB" dmesg | "$BB" grep -q "$rear_armed"; then
                            ready=yes
                            break
                        fi
                        kill -0 "$rear_link_pid" 2>/dev/null || break
                        "$BB" sleep 0.1
                    done
                    if [ "$ready" != yes ]; then
                        wait "$rear_link_pid" || true
                        log "$("$BB" cat /run/g955n-rear-link.log)"
                        stop 'Rear CSIS0 receiver did not arm'
                    fi
                    ;;
            esac
            set --
            case "$module: $("$BB" cat /proc/cmdline) " in
                g955n-s5k2l2-readback:*" g955n.rear_camera_stream=1 "*) set -- stream_probe=1 ;;
            esac
            case "$module: $("$BB" cat /proc/cmdline) " in
                g955n-s5k2l2-readback:*" g955n.rear_camera_companion=1 "*)
                    set -- "$@" companion_readback=1
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.rear_camera_companion_fw=1 "*) set -- "$@" companion_fw_check=1 ;;
                    esac
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.rear_camera_companion_start=1 "*) set -- "$@" companion_fw_start=1 ;;
                    esac
                    case " $("$BB" cat /proc/cmdline) " in
                        *" g955n.rear_camera_companion_link=1 "*) set -- "$@" companion_link_probe=1 ;;
                    esac
                    ;;
            esac
            if ! "$BB" insmod "/bin/$module.ko" "$@" >/run/g955n-rear-insmod.log 2>&1; then
                log "$("$BB" cat /run/g955n-rear-insmod.log)"
                stop "Rear camera module load failed: $module"
            fi
        done
        if [ -n "$rear_link_pid" ]; then
            wait "$rear_link_pid" || true
        fi
        case " $("$BB" cat /proc/cmdline) " in
            *" g955n.rear_camera_companion_rom=1 "*)
                if [ -f /bin/spi-s3c64xx.ko ] && [ ! -d /sys/module/spi_s3c64xx ] &&
                   ! "$BB" insmod /bin/spi-s3c64xx.ko >/run/g955n-rear-rom.log 2>&1; then
                    log "$("$BB" cat /run/g955n-rear-rom.log)"
                    stop 'Rear camera SPI controller module load failed'
                fi
                if ! "$BB" insmod /bin/g955n-camera-rom-id.ko companion_rom_check=1 >/run/g955n-rear-rom.log 2>&1; then
                    log "$("$BB" cat /run/g955n-rear-rom.log)"
                    stop 'Rear camera ROM module load failed'
                fi
                set -- /sys/bus/spi/drivers/g955n-camera-rear-rom/spi*.*
                [ -L "$1" ] || log 'Rear camera ROM did not bind'
                ;;
        esac
        if [ -f /bin/g955n-rear-camera-state.ko ]; then
            # The read-only snapshot exits with ECANCELED after logging.
            "$BB" insmod /bin/g955n-rear-camera-state.ko 2>/dev/null || true
        fi
        ;;
esac

case " $("$BB" cat /proc/cmdline) " in
    *" g955n.panfrost_diag=1 "*)
        boot_timing panfrost-probe-start
        probe_panfrost_render || true
        boot_timing panfrost-probe-end
        ;;
esac

case " $("$BB" cat /proc/cmdline) " in
    *" g955n.ufs_boot=1 "*) ;;
    *) stop 'Read-only check complete' ;;
esac
if [ -n "$diag_pid" ]; then
    [ -n "$usb_handoff_done" ] || wait_for_usb_handoff || true
fi

# Mount the verified Ubuntu filesystem afresh so ext4 can replay its journal.
efsdev=$(partdev EFS) || stop 'UFS EFS unavailable'
boot_timing root-remount-start
"$BB" umount /newroot || stop 'Cannot unmount read-only root'
"$BB" mount -t ext4 -o rw,noatime "$rootdev" /newroot ||
    stop 'Ubuntu root mount failed'
boot_timing root-remount-ready
for dir in dev proc sys run efs; do
    [ -d "/newroot/$dir" ] || stop "Missing Ubuntu mountpoint $dir"
done
boot_timing efs-mount-start
"$BB" mount -t ext4 -o ro,noload "$efsdev" /newroot/efs ||
    stop 'Read-only EFS mount failed'
boot_timing efs-mount-ready
prepare_ubuntu_services || stop 'Cannot stage Ubuntu services'
case " $("$BB" cat /proc/cmdline) " in
    *" g955n.ubuntu_return=1 "*) prepare_ubuntu_trial_return || stop 'Cannot stage Ubuntu return timer' ;;
esac
case " $("$BB" cat /proc/cmdline) " in
    *" g955n.desktop=1 "*)
        boot_timing desktop-prepare-start
        prepare_ubuntu_desktop || log 'Cannot stage Ubuntu framebuffer desktop'
        boot_timing desktop-prepare-end
        ;;
esac
case " $("$BB" cat /proc/cmdline) " in
    *" g955n.desktop_suspend=1 "*) prepare_decon_suspend || log 'Cannot stage DECON suspend policy' ;;
esac
case " $("$BB" cat /proc/cmdline) " in
    *" g955n.transport_evidence=1 "*) prepare_transport_evidence || log 'Cannot stage transport evidence' ;;
esac
log 'Handing PID 1 to Ubuntu systemd'
boot_timing switch-root
for dir in proc sys run dev; do
    "$BB" mount --move "/$dir" "/newroot/$dir" ||
        stop "Cannot move $dir to Ubuntu root"
done
# Release ACM only after the last mount succeeds. Ubuntu reopens it via getty.
if [ -n "$diag_pid" ]; then
    kill "$diag_pid" 2>/dev/null || true
fi
if [ -c /newroot/dev/pmsg0 ]; then
    printf 'G955N BOOT STAGE mounts-moved\n' > /newroot/dev/pmsg0 || true
fi
exec "$BB" switch_root /newroot /sbin/init
