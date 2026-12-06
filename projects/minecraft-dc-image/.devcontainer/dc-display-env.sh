# Wires GUI apps (the Minecraft client) to the host. Three independent things:
#
#   window  the browser desktop (DISPLAY=:1, port 6080) by default, because it
#           is the only route with pointer lock. Set here rather than left to
#           the environment: VS Code forwards the host's X display into the
#           container as DISPLAY, and a game sent there cannot lock the mouse.
#           DC_DISPLAY=wslg  native WSLg window instead; fine for tools, but
#                            the camera stops once the pointer leaves the window
#           DC_DISPLAY=host  leave DISPLAY as the environment set it
#   sound   WSLg's PulseAudio, when /mnt/wslg is mounted
#   GPU     Mesa's d3d12 driver, when /dev/dxg and /usr/lib/wsl are passed in
#
# Sourced, not executed: POSIX sh only, and never `exit`.

if [ -S /mnt/wslg/PulseServer ]; then
    export PULSE_SERVER=unix:/mnt/wslg/PulseServer
    # WSLg's audio link crackles on the ~50 ms buffer OpenAL asks for; 100 ms
    # is clean and not noticeable in game.
    export PULSE_LATENCY_MSEC="${PULSE_LATENCY_MSEC:-100}"
fi

# Mesa's d3d12 driver talks to the host through /dev/dxg and the libraries WSL
# keeps in /usr/lib/wsl/lib. Mesa does not pick d3d12 by itself over X11, so
# name it -- but only when both are present, because a named driver that
# cannot load is an error, not a software fallback.
if [ -e /dev/dxg ] && [ -d /usr/lib/wsl/lib ]; then
    export GALLIUM_DRIVER="${GALLIUM_DRIVER:-d3d12}"
    case ":${LD_LIBRARY_PATH:-}:" in
        *:/usr/lib/wsl/lib:*) ;;
        *) export LD_LIBRARY_PATH="/usr/lib/wsl/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ;;
    esac
fi

if [ "${DC_DISPLAY:-}" != "host" ]; then
    export DISPLAY=:1
fi

if [ "${DC_DISPLAY:-}" = "wslg" ] && [ -S /mnt/wslg/.X11-unix/X0 ]; then
    # X clients only look in /tmp/.X11-unix. Link WSLg's socket in under its
    # own display number: :0 belongs to VS Code's X11 forwarding and :1 to the
    # browser desktop.
    if [ ! -e /tmp/.X11-unix/X10 ]; then
        mkdir -p /tmp/.X11-unix 2>/dev/null
        ln -s /mnt/wslg/.X11-unix/X0 /tmp/.X11-unix/X10 2>/dev/null
    fi
    if [ -e /tmp/.X11-unix/X10 ]; then
        export DISPLAY=:10

        # WSLg keeps drawing the Windows arrow over a game that hides its
        # cursor; the shim makes the hidden cursor one it does forward.
        # DC_WSLG_CURSOR_SHIM=0 turns it off.
        if [ "${DC_WSLG_CURSOR_SHIM:-1}" != "0" ] && [ -f /usr/local/lib/libwslg-cursor-shim.so ]; then
            case " ${LD_PRELOAD:-} " in
                *" /usr/local/lib/libwslg-cursor-shim.so "*) ;;
                *) export LD_PRELOAD="/usr/local/lib/libwslg-cursor-shim.so${LD_PRELOAD:+ $LD_PRELOAD}" ;;
            esac
        fi
    fi
fi
