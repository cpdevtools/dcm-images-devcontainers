# Picks where GUI apps (the Minecraft client) show up and where audio goes.
#
#   /mnt/wslg mounted -> native window on the Windows desktop, sound through
#                        WSLg's PulseAudio, GPU when /dev/dxg is passed in too
#   otherwise         -> the noVNC desktop (DISPLAY=:1, port 6080), no sound
#
# DC_DISPLAY=vnc forces the noVNC desktop even when WSLg is mounted.
#
# Sourced, not executed: POSIX sh only, and never `exit`.
if [ "${DC_DISPLAY:-auto}" != "vnc" ] && [ -S /mnt/wslg/.X11-unix/X0 ]; then
    # X clients only look in /tmp/.X11-unix. Link WSLg's socket in under its
    # own display number rather than mounting over the directory: :0 belongs to
    # VS Code's X11 forwarding and :1 to the noVNC desktop.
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

    if [ -S /mnt/wslg/PulseServer ]; then
        export PULSE_SERVER=unix:/mnt/wslg/PulseServer
    fi

    # GPU: Mesa's d3d12 driver talks to the host through /dev/dxg and the
    # libraries WSL keeps in /usr/lib/wsl/lib. Mesa does not pick d3d12 by
    # itself over X11, so name it -- but only when both are present, because a
    # named driver that cannot load is an error, not a software fallback.
    if [ -e /dev/dxg ] && [ -d /usr/lib/wsl/lib ]; then
        export GALLIUM_DRIVER="${GALLIUM_DRIVER:-d3d12}"
        case ":${LD_LIBRARY_PATH:-}:" in
            *:/usr/lib/wsl/lib:*) ;;
            *) export LD_LIBRARY_PATH="/usr/lib/wsl/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ;;
        esac
    fi
fi
