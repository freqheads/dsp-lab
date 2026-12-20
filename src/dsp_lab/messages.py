"""Service message-thread work required by the local plugin host on macOS."""
import ctypes
import sys
import time


def pump_messages(seconds=0.1):
    """Service the current macOS run loop for the requested duration in seconds.

    Some plugin hosts need message-thread callbacks while initializing. On other
    platforms this is only a timed wait. Call from the host's message thread;
    this helper does not create a GUI thread or initialize a particular device.
    """
    if sys.platform != 'darwin':
        time.sleep(seconds)
        return
    core = ctypes.CDLL('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
    core.CFRunLoopRunInMode.argtypes = [ctypes.c_void_p, ctypes.c_double, ctypes.c_bool]
    mode = ctypes.c_void_p.in_dll(core, 'kCFRunLoopDefaultMode')
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        core.CFRunLoopRunInMode(mode, min(.02, max(0, end-time.monotonic())), False)
