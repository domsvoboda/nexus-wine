/* Nexus Guide. Called only under udev_cs, only for Steam's virtual evdev
 * gamepad. The socket exchanges lease state, never controller input or text. */
#include <sys/stat.h>
static struct guide_state
{
    struct lnxev_device *pad;
    int fd;
    BOOL armed, pending, pair, captured, acknowledged, dropped, unsynced;
    unsigned int since, ping, heard, retry;
    struct input_event first;
    unsigned int down, suppressed, axes, suppressed_axes;
} guide = { .fd = -1 };

static unsigned int guide_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return (unsigned int)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void guide_sync(struct unix_device *iface)
{
    struct hid_device_state *hid = &iface->hid_device_state;
    if (hid_device_sync_report(iface))
        bus_event_queue_input_report(&event_queue, iface, hid->report_buf, hid->report_len);
}

static void guide_release(void)
{
    if (guide.pending)
    {
        struct unix_device *iface = &guide.pad->base.unix_device;
        /* A tap shorter than the chord window must still produce TWO reports. */
        set_report_from_event(iface, &guide.first);
        guide_sync(iface);
    }
    if (guide.pair)
    {
        /* An unrelated control that cancels the chord belongs to the game. */
        unsigned int mask = (1u << guide.pad->button_map[BTN_SELECT]) | (1u << guide.pad->button_map[BTN_START]);
        guide.suppressed |= guide.down & mask;
    }
    if (guide.captured)
    {
        guide.suppressed |= guide.down;
        guide.suppressed_axes |= guide.axes;
    }
    guide.pending = guide.pair = guide.captured = guide.acknowledged = FALSE;
}

static void guide_disconnect(void)
{
    guide_release();
    if (guide.fd >= 0) close(guide.fd);
    guide.fd = -1;
    guide.armed = FALSE;
    guide.retry = guide_time();
}

static void guide_remove(struct lnxev_device *pad)
{
    if (pad != guide.pad) return;
    if (guide.fd >= 0) close(guide.fd);
    guide = (struct guide_state){ .fd = -1 };
}

static int guide_connect(const char *name)
{
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    struct stat node;
    struct ucred peer;
    socklen_t len = sizeof(peer);
    int fd;
    if (strlen(name) != 32 || strspn(name, "0123456789abcdef") != 32) return -1;
    memcpy(addr.sun_path + 1, "nexus-guide-", 12);
    memcpy(addr.sun_path + 13, name, 32);
    if (fstat(guide.pad->base.device_fd, &node) || !S_ISCHR(node.st_mode)) return -1;
    if (snprintf(addr.sun_path + 45, sizeof(addr.sun_path) - 45, "%016llx%016llx",
                 (unsigned long long)node.st_rdev, (unsigned long long)node.st_ino) != 32) return -1;
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0) return -1;
    if (connect(fd, (struct sockaddr *)&addr, offsetof(struct sockaddr_un, sun_path) + 77) ||
        getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &len) || len != sizeof(peer) || peer.uid != geteuid())
    {
        close(fd);
        return -1;
    }
    return fd;
}

static void guide_neutral(void)
{
    struct unix_device *iface = &guide.pad->base.unix_device;
    unsigned int i;
    for (i = 0; i < 6; ++i) hid_device_set_abs_axis(iface, i, 0);
    for (i = 0; i < 17; ++i) hid_device_set_button(iface, i, FALSE);
    hid_device_set_hatswitch_x(iface, 0, 0);
    hid_device_set_hatswitch_y(iface, 0, 0);
    guide_sync(iface);
}

static void guide_resync(struct lnxev_device *pad, BOOL suppress);

/* Return the next poll deadline. No additional wakeups outside an opted-in
 * session. Never keep a pad captured on a dead/missing launcher. */
static int guide_tick(void)
{
    const char *name = getenv("NEXUS_GUIDE_SESSION");
    struct lnxev_device *pad = NULL;
    unsigned int now;
    char buf[32], state;
    int n, i;
    if (!name) return -1;
    for (i = 2; i < poll_count; ++i)
    {
        if (!poll_devs[i]->guide_virtual) continue;
        if (pad) { pad = NULL; break; }
        pad = lnxev_impl_from_unix_device(&poll_devs[i]->unix_device);
    }
    if (!pad)
    {
        if (guide.fd >= 0) guide_disconnect();
        return 250;
    }
    now = guide_time();
    if (pad != guide.pad)
    {
        guide_remove(guide.pad);
        guide.pad = pad;
        guide.retry = now - 500;
        /* Pre-existing controls belong to the game. Track their release
         * before accepting any new opener, without swallowing that release. */
        guide_resync(pad, FALSE);
    }
    if (guide.dropped || guide.unsynced) return -1;
    if (guide.fd < 0 && now - guide.retry >= 500)
    {
        guide.retry = now;
        guide.fd = guide_connect(name);
        guide.heard = now;
    }
    if (guide.fd < 0) return 500;
    n = recv(guide.fd, buf, sizeof(buf), MSG_DONTWAIT);
    if (!n || (n < 0 && errno != EAGAIN && errno != EINTR) || now - guide.heard > 750) goto lost;
    for (i = 0; i < n; ++i)
    {
        guide.heard = now;
        if (buf[i] == 'K' && guide.captured) guide.acknowledged = TRUE;
        else if (buf[i] == 'A') guide.armed = TRUE;
        else if (buf[i] == 'P' && !guide.captured && !guide.pending && !guide.pair && !guide.down && !guide.axes)
        {
            guide_neutral();
            guide.captured = TRUE;
            guide.since = now;
            guide.ping = now - 100;
        }
        else if (buf[i] != 'P') goto lost;
    }
    if (guide.pending && now - guide.since >= 100) guide_release();
    if (guide.pair && now - guide.since >= 500)
    {
        guide_neutral();
        guide.pair = FALSE;
        guide.captured = TRUE;
        guide.since = now;
        guide.ping = now - 100;
    }
    if (guide.captured && !guide.acknowledged && now - guide.since > 500) goto lost;
    if (now - guide.ping >= 80)
    {
        guide.ping = now;
        state = guide.captured ? 'O' : 'I';
        if (send(guide.fd, &state, 1, MSG_NOSIGNAL) != 1) goto lost;
    }
    if (guide.pending) return 100 - (now - guide.since);
    return guide.captured || guide.pair ? 10 : 80;
lost:
    guide_disconnect();
    return 500;
}

static BOOL guide_filter(struct lnxev_device *pad, struct input_event *event);

/* After overflow the kernel requires discarding through SYN_REPORT and
 * querying actual state. Do not replay ambiguous held actions into the game.
 * If the snapshot fails, leave the original Wine path active until replug. */
static void guide_resync(struct lnxev_device *pad, BOOL suppress)
{
    BYTE keys[(KEY_CNT + 7) / 8] = {0};
    struct input_event event = {0};
    struct input_absinfo abs;
    int i, fd = pad->base.device_fd;
    guide.dropped = FALSE;
    guide.unsynced = TRUE;
    guide.down = guide.axes = guide.suppressed = guide.suppressed_axes = 0;
    if (ioctl(fd, EVIOCGKEY(sizeof(keys)), keys) < 0) return;
    event.type = EV_KEY;
    event.value = 1;
    for (i = BTN_MISC; i < KEY_CNT; ++i)
    {
        if (!test_bit(keys, i)) continue;
        event.code = i;
        guide_filter(pad, &event);
    }
    event.type = EV_ABS;
    for (i = 0; i < ABS_CNT; ++i)
    {
        if (!pad->abs_map[i] && !((i == ABS_HAT0X || i == ABS_HAT0Y) && pad->hat_map[i - ABS_HAT0X])) continue;
        if (ioctl(fd, EVIOCGABS(i), &abs) < 0) return;
        event.code = i;
        event.value = abs.value;
        guide_filter(pad, &event);
    }
    if (suppress)
    {
        guide.suppressed = guide.down;
        guide.suppressed_axes = guide.axes;
    }
    guide.unsynced = FALSE;
}

static BOOL guide_filter(struct lnxev_device *pad, struct input_event *event)
{
    unsigned int bit, old, now;
    int code = event->code;
    BOOL chord, down;
    if (pad != guide.pad) return FALSE;
    if (guide.dropped)
    {
        if (event->type == EV_SYN && code == SYN_REPORT) guide_resync(pad, TRUE);
        return TRUE;
    }
    if (event->type == EV_SYN && code == SYN_DROPPED)
    {
        /* Do not replay a pending button after losing the device stream. */
        guide.pending = FALSE;
        guide_disconnect();
        guide_neutral();
        guide.dropped = TRUE;
        return TRUE;
    }
    if (event->type == EV_ABS && code < ABS_CNT)
    {
        int axis = pad->abs_map[code];
        if (code == ABS_HAT0X || code == ABS_HAT0Y)
        {
            bit = 1u << (code == ABS_HAT0X ? 7 : 8);
            down = event->value != 0;
        }
        else if (axis >= 1 && axis <= 6)
        {
            int64_t range = (int64_t)pad->abs_max[code] - pad->abs_min[code];
            int64_t pos = (int64_t)event->value - pad->abs_min[code];
            bit = 1u << axis;
            down = axis >= 5 ? pos * 12 > range : llabs(2 * pos - range) * 4 > range;
        }
        else return guide.captured;
        if (down) guide.axes |= bit;
        else guide.axes &= ~bit;
        if (guide.suppressed_axes & bit)
        {
            guide.suppressed_axes &= guide.axes;
            return TRUE;
        }
        if (guide.captured) return TRUE;
        if (guide.axes && guide.pair) { guide_release(); return FALSE; }
        if (guide.axes && guide.pending) guide_release();
        return FALSE; /* Chord tolerance is not the game's deadzone. */
    }
    if (event->type != EV_KEY || code >= KEY_CNT) return guide.captured && event->type != EV_FF_STATUS;
    if (!pad->button_map[code] || pad->button_map[code] >= 32) return guide.captured;
    bit = 1u << pad->button_map[code];
    old = guide.down;
    down = !!event->value;
    if (down) guide.down |= bit;
    else guide.down &= ~bit;
    if (guide.suppressed & bit)
    {
        guide.suppressed &= guide.down;
        return TRUE;
    }
    if (guide.captured) return TRUE;
    chord = code == BTN_SELECT || code == BTN_START;
    if (guide.pair)
    {
        if (!down || !chord) guide_release();
        return chord;
    }
    now = guide_time();
    if (guide.pending)
    {
        if (chord && down && !(old & bit) && now - guide.since < 100)
        {
            guide.pending = FALSE;
            guide.pair = TRUE;
            guide.since = now;
            return TRUE;
        }
        guide_release();
        return FALSE;
    }
    if (!guide.armed || !down || !chord || old || guide.axes) return FALSE;
    guide.first = *event;
    guide.pending = TRUE;
    guide.since = now;
    return TRUE;
}
