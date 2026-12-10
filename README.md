# dcm-images-devcontainers

Devcontainer base images for cpdevtools projects, published to
`ghcr.io/cpdevtools/dcm-images-devcontainers/<image>`.

| Image                          | Built on                    | Adds                                                      |
| ------------------------------ | --------------------------- | --------------------------------------------------------- |
| `base-dc-image`                | `typescript-node:24-trixie` | Docker CLI, gh, Java 21, tsx, dcman                       |
| `typescript-dc-image`          | `base-dc-image`             | —                                                         |
| `angular-dc-image`             | `base-dc-image`             | Angular CLI, Android SDK                                  |
| `dotnet-dc-image`              | `base-dc-image`             | .NET 11, 10, 9, 8 and 6 SDKs, C# extension                |
| `dotnet-edge-dc-image`         | `base-dc-image`             | The same SDKs, C# Dev Kit extension instead of the C# one |
| `angular-dotnet-dc-image`      | `angular-dc-image`          | The same SDKs and C# extension as `dotnet-dc-image`       |
| `angular-dotnet-edge-dc-image` | `dotnet-edge-dc-image`      | Angular CLI                                               |
| `java-dc-image`                | `base-dc-image`             | JDK 17 + 25, Gradle, Maven                                |
| `minecraft-dc-image`           | `java-dc-image`             | Client runtime libs, KasmVNC desktop                      |

Each image is a workspace project under `projects/<image>/` with a `.devcontainer/` definition,
built with `devcontainer build`. Derived images `FROM <parent>:latest` — the local tag the parent's
build produced in the same run — so every image in a release is layered on that release's own base.

## Java

`java-dc-image` keeps JDK 21 as the default and adds 17 and 25 (SDKMAN, so Gradle toolchains find
all three), plus Gradle and Maven. Their caches persist under `.devcontainer/.data` like the pnpm
and NuGet ones: `GRADLE_USER_HOME` points at `.data/gradle`, and `~/.m2` is a link to `.data/m2`.

## Minecraft modding

`minecraft-dc-image` is loader-agnostic. NeoForge, Fabric Loom and Forge all download the game
through Gradle, so the image only adds what the client needs to start: Mesa, GLFW's X11
dependencies, audio client libraries and a desktop to show the window on.

JDK 25 is the default here (21 in `java-dc-image`), because current Loom needs Gradle itself to run
on it, also for 1.21 projects; the game still runs on the JDK its toolchain asks for. A project
whose Gradle is too old for 25 can switch per shell with `sdk use java <version>` or pin
`org.gradle.java.home`.

Run and debug the client the way the loader documents it — let it generate the VS Code launch
configurations (NeoForge on project sync; Loom: `./gradlew vscode`) and press F5 on the client run,
or run `./gradlew runClient --debug-jvm` and attach to port 5005. Breakpoints and hot code replace
work either way.

### The desktop

The game window opens on a [KasmVNC](https://github.com/kasmtech/KasmVNC) desktop inside the
container, shown in a browser tab on forwarded port `6080`. It starts with the container
(`dc-desktop start|stop|restart|status`). A browser tab is used rather than a native window because
it is the only route with pointer lock: click into the page and the mouse is captured, so the
camera turns freely. `Esc` releases it.

- **Turn off raw mouse input**, or the camera snaps: _Options → Controls → Mouse Settings → Raw
  Input: OFF_, or put `rawMouseInput:false` in the project's `run/options.txt`.
- No password: the desktop listens on the container's loopback only, which VS Code port forwarding
  reaches. `DC_DESKTOP_INTERFACE=0.0.0.0` is needed to publish the port from docker instead — bind
  it to the host's loopback (`"127.0.0.1:6080:6080"`).
- `DC_DESKTOP_SIZE`, `DC_DESKTOP_PORT` and `DC_DESKTOP_GAME_MODE` are described in `dc-desktop`.
- Keys acting stuck after Alt-Tab (the browser never passes on Alt's release): `dc-desktop
  release-keys`.

### Sound and GPU (WSL2)

Without anything else the game renders in software and is silent. On WSL2, pass WSLg and the GPU
in from the instance's `docker-compose.yml`:

```yaml
services:
  devcontainer:
    volumes:
      - /mnt/wslg:/mnt/wslg # sound
      - /usr/lib/wsl:/usr/lib/wsl:ro # GPU
    devices:
      - /dev/dxg # GPU
    environment:
      # only with more than one GPU: part of the adapter's name
      - MESA_D3D12_DEFAULT_ADAPTER_NAME=AMD
```

The image detects each of these in every shell and sets `PULSE_SERVER` and the GPU driver itself.
Reload the VS Code window after changing them, so the debugger picks the new environment up.

With more than one GPU the default is whichever Windows lists first, and faster hardware is not
automatically the better pick: in testing an RTX 5090 dropped to ~2 fps whenever terrain loaded,
while an integrated AMD chip held a steady rate.

`DC_DISPLAY=wslg` sends windows to the Windows desktop through WSLg instead of the browser. That is
fine for ordinary GUI tools, but WSLg has no pointer lock, so a game's camera stops turning once
the pointer leaves the window. (`wslg-cursor-shim.c` at least hides the cursor there.)
`DC_DISPLAY=host` leaves `DISPLAY` to the environment.

## Releases

Releases are driven by [cpdevtools/git-flow](https://github.com/cpdevtools/git-flow):

- Every push keeps a draft **release PR** (`release/<branch>`) up to date.
- Merging that PR builds all images in dependency order, packs them (`gitflow pack`) and publishes
  each to ghcr as `<image>:<version>` plus `latest`/`next` floating tags.
- Versions live in `.publish/versions.yml` (`0.0.0-MAIN` placeholder in every manifest). Bump with
  `pnpm gitflow version`.
- Release tags are `<image>/v<version>` per image, plus `MAIN/v<version>` and `v<version>`.

## Development

```bash
pnpm install
pnpm build                              # all images, dependency order
pnpm --filter base-dc-image run build   # one image → base-dc-image:latest
pnpm check                              # dependency pins + syncpack
pnpm fix                                # apply pins, format, drop local tags
```
