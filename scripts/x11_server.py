import os
import shutil
import subprocess
import time


def available():
    return shutil.which("Xvfb") is not None


def have_xlib():
    try:
        import Xlib
    except ImportError:
        return False
    return True


def start_server(width=1920, height=1080, timeout=30):
    reader, writer = os.pipe()
    process = subprocess.Popen(["Xvfb", "-displayfd", str(writer), "-screen", "0", "%dx%dx24" % (width, height), "-nolisten", "tcp", "-noreset"], pass_fds=(writer,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(writer)
    deadline = time.time() + timeout
    text = b""
    os.set_blocking(reader, False)
    while time.time() < deadline and b"\n" not in text:
        try:
            chunk = os.read(reader, 64)
            if chunk:
                text += chunk
            elif process.poll() is not None:
                break
        except BlockingIOError:
            time.sleep(0.05)
    os.close(reader)
    if b"\n" not in text:
        process.kill()
        return None, None
    return process, ":" + text.decode().strip()


def stop_server(process):
    process.terminate()
    try:
        process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        process.kill()


def set_resolution(display_name, dpi):
    from Xlib import Xatom, display
    connection = display.Display(display_name)
    root = connection.screen().root
    root.change_property(Xatom.RESOURCE_MANAGER, Xatom.STRING, 8, ("Xft.dpi:\t%d\n" % dpi).encode())
    connection.sync()
    connection.close()


def find_windows(display_name, title):
    from Xlib import display
    connection = display.Display(display_name)
    found = []

    def visit(window, depth):
        try:
            children = window.query_tree().children
        except Exception:
            return
        for child in children:
            try:
                name = child.get_wm_name()
            except Exception:
                name = None
            if isinstance(name, bytes):
                name = name.decode("utf-8", "replace")
            if name and title in name:
                found.append(child.id)
            elif depth < 3:
                visit(child, depth + 1)

    visit(connection.screen().root, 0)
    connection.close()
    return found


def resize_window(display_name, window_id, width, height):
    from Xlib import display
    connection = display.Display(display_name)
    window = connection.create_resource_object("window", window_id)
    window.configure(width=width, height=height)
    connection.sync()
    connection.close()


def move_window(display_name, window_id, x, y):
    from Xlib import display
    connection = display.Display(display_name)
    window = connection.create_resource_object("window", window_id)
    window.configure(x=x, y=y)
    connection.sync()
    connection.close()


def have_window_manager():
    return shutil.which("openbox") is not None


def start_window_manager(display_name):
    environment = dict(os.environ)
    environment["DISPLAY"] = display_name
    process = subprocess.Popen(["openbox", "--sm-disable"], env=environment, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(2.0)
    if process.poll() is not None:
        return None
    return process


def set_maximized(display_name, window_id, on):
    from Xlib import X, display, protocol
    connection = display.Display(display_name)
    root = connection.screen().root
    window = connection.create_resource_object("window", window_id)
    state = connection.intern_atom("_NET_WM_STATE")
    horizontal = connection.intern_atom("_NET_WM_STATE_MAXIMIZED_HORZ")
    vertical = connection.intern_atom("_NET_WM_STATE_MAXIMIZED_VERT")
    message = protocol.event.ClientMessage(window=window, client_type=state, data=(32, [1 if on else 0, horizontal, vertical, 1, 0]))
    root.send_event(message, event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask)
    connection.sync()
    connection.close()
