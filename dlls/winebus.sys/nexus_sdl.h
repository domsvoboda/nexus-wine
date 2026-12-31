/* Desktop Overlay. Only SDL's existing mapped controller reports, under
 * sdl_cs. No global grab, changes to mappings or alternate device creation. */
static const char *desktop_session;
static const char *(*desktop_path)(SDL_Joystick *);
static unsigned int desktop_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_BOOTTIME, &t);
    return (unsigned int)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static int desktop_connect(const struct desktop_pad *p)
{
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    struct ucred peer;
    socklen_t len = sizeof(peer);
    int fd;
    if (snprintf(addr.sun_path + 1, sizeof(addr.sun_path) - 1, "nexus-guide-%s%016llx%016llx",
                 desktop_session, p->dev, p->ino) != 76) return -1;
    if ((fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0)) < 0) return -1;
    if (connect(fd, (struct sockaddr *)&addr, offsetof(struct sockaddr_un, sun_path) + 77) ||
        getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &len) || len != sizeof(peer) || peer.uid != geteuid())
    {
        close(fd);
        return -1;
    }
    return fd;
}
static BOOL desktop_moved(int axis, int value)
{
    return axis >= SDL_CONTROLLER_AXIS_TRIGGERLEFT ? value > 2730 : abs(value) > 8192;
}
static void desktop_init(struct sdl_device *impl)
{
    struct desktop_pad *p = &impl->desktop;
    struct stat node;
    const char *path;
    *p = (struct desktop_pad){ .fd = -1 };
    if (!desktop_session || !impl->sdl_controller || !(path = desktop_path(impl->sdl_joystick)) ||
        strncmp(path, "/dev/input/event", 16) || !path[16] || path[16 + strspn(path + 16, "0123456789")] ||
        lstat(path, &node) || !S_ISCHR(node.st_mode)) return;
    p->dev = node.st_rdev;
    p->ino = node.st_ino;
}
/* Events between descriptor creation and start are ignored by Wine. */
static void desktop_seed(struct sdl_device *impl)
{
    struct desktop_pad *p = &impl->desktop;
    int i;
    if (!p->ino) return;
    p->down = p->axes = 0;
    p->retry = desktop_now() - 150;
    for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX && i < 32; ++i)
        if (pSDL_GameControllerGetButton(impl->sdl_controller, i)) p->down |= 1u << i;
    for (i = 0; i < SDL_CONTROLLER_AXIS_MAX; ++i)
        if (desktop_moved(i, pSDL_GameControllerGetAxis(impl->sdl_controller, i))) p->axes |= 1u << i;
}
static void desktop_release(struct sdl_device *impl)
{
    struct desktop_pad *p = &impl->desktop;
    if (p->pending) set_report_from_controller_event(impl, &p->first);
    if (p->pair || p->captured) p->blocked |= p->down;
    if (p->captured) p->blocked_axes |= p->axes;
    p->pending = p->pair = p->captured = p->ack = FALSE;
}
static void desktop_close(struct sdl_device *impl)
{
    struct desktop_pad *p = &impl->desktop;
    if (p->fd >= 0) close(p->fd);
    p->fd = -1;
    p->armed = FALSE;
}
static void desktop_tick(struct sdl_device *impl, BOOL unique, unsigned int now)
{
    struct desktop_pad *p = &impl->desktop;
    char buf[32], state;
    int n, i;
    if (!p->ino || !impl->started) return;
    if (!unique) goto lost;
    if (p->fd < 0)
    {
        if (now - p->retry < 150) return;
        p->retry = now;
        if ((p->fd = desktop_connect(p)) < 0) return;
        p->heard = now;
        p->ping = now - 80;
    }
    n = recv(p->fd, buf, sizeof(buf), MSG_DONTWAIT);
    if (!n || (n < 0 && errno != EAGAIN && errno != EINTR) || now - p->heard > 250) goto lost;
    for (i = 0; i < n; ++i)
    {
        p->heard = now;
        if (buf[i] == 'A') p->armed = TRUE;
        else if (buf[i] == 'K' && p->captured) p->ack = TRUE;
        else if (buf[i] != 'P') goto lost;
    }
    if (p->pending && now - p->since >= 65) desktop_release(impl);
    if (p->pair && now - p->since >= 500)
    {
        struct unix_device *iface = &impl->unix_device;
        struct hid_device_state *hid = &iface->hid_device_state;
        for (i = 0; i < 6; ++i) hid_device_set_abs_axis(iface, i, 0);
        bus_event_queue_input_report(&event_queue, iface, hid->report_buf, hid->report_len);
        p->pair = FALSE;
        p->captured = TRUE;
        p->since = now;
        p->ping = now - 80;
    }
    if (p->captured && !p->ack && now - p->since > 500) goto lost;
    if (now - p->ping >= 80)
    {
        p->ping = now;
        state = p->captured ? 'O' : 'I';
        if (send(p->fd, &state, 1, MSG_NOSIGNAL) != 1) goto lost;
    }
    return;
lost:
    desktop_release(impl);
    desktop_close(impl);
    p->retry = now;
}
static BOOL desktop_filter(struct sdl_device *impl, SDL_Event *event, unsigned int now)
{
    struct desktop_pad *p = &impl->desktop;
    unsigned int old = p->down, bit;
    BOOL chord, down;
    if (!p->ino) return FALSE;
    if (event->type == SDL_CONTROLLERAXISMOTION)
    {
        if (event->caxis.axis >= 6) return FALSE;
        bit = 1u << event->caxis.axis;
        if (desktop_moved(event->caxis.axis, event->caxis.value)) p->axes |= bit;
        else p->axes &= ~bit;
        if (p->blocked_axes & bit) { p->blocked_axes &= p->axes; return TRUE; }
        if (p->captured) return TRUE;
        if (p->axes && (p->pair || p->pending)) desktop_release(impl);
        return FALSE;
    }
    if (event->cbutton.button >= 32) return FALSE;
    bit = 1u << event->cbutton.button;
    chord = event->cbutton.button == SDL_CONTROLLER_BUTTON_BACK || event->cbutton.button == SDL_CONTROLLER_BUTTON_START;
    down = event->type == SDL_CONTROLLERBUTTONDOWN;
    if (down) p->down |= bit;
    else p->down &= ~bit;
    if (p->blocked & bit) { p->blocked &= p->down; return TRUE; }
    if (p->captured) return TRUE;
    if (p->pair)
    {
        if (!chord) p->down = old;
        desktop_release(impl);
        if (!chord && down) p->down |= bit;
        return chord;
    }
    if (p->pending)
    {
        if (chord && down && !(old & bit) && now - p->since < 65)
        {
            p->pending = FALSE;
            p->pair = TRUE;
            p->since = now;
            return TRUE;
        }
        desktop_release(impl);
        return FALSE;
    }
    if (!p->armed || !down || !chord || old || p->axes) return FALSE;
    p->first = *event;
    p->pending = TRUE;
    p->since = now;
    return TRUE;
}
