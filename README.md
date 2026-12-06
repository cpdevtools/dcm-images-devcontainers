# dcm-images-devcontainers

Devcontainer base images for cpdevtools projects, published to
`ghcr.io/cpdevtools/dcm-images-devcontainers/<image>`.

| Image                          | Built on                    | Adds                                |
| ------------------------------ | --------------------------- | ----------------------------------- |
| `base-dc-image`                | `typescript-node:24-trixie` | Docker CLI, gh, Java 21, tsx, dcman |
| `typescript-dc-image`          | `base-dc-image`             | —                                   |
| `angular-dc-image`             | `base-dc-image`             | Angular CLI, Android SDK            |
| `dotnet-dc-image`              | `base-dc-image`             | .NET SDKs (stable line)             |
| `dotnet-edge-dc-image`         | `base-dc-image`             | .NET SDKs (latest line)             |
| `angular-dotnet-dc-image`      | `angular-dc-image`          | .NET SDKs (stable line)             |
| `angular-dotnet-edge-dc-image` | `dotnet-edge-dc-image`      | Angular CLI                         |
| `java-dc-image`                | `base-dc-image`             | JDK 17 + 25, Gradle, Maven          |
| `minecraft-dc-image`           | `java-dc-image`             | Client runtime libs, noVNC desktop  |

Each image is a workspace project under `projects/<image>/` with a `.devcontainer/` definition,
built with `devcontainer build`. Derived images `FROM <parent>:latest` — the local tag the parent's
build produced in the same run — so every image in a release is layered on that release's own base.

## Java

`java-dc-image` keeps JDK 21 as the default and adds 17 and 25 (SDKMAN, so Gradle toolchains find
all three), plus Gradle and Maven. Their caches persist under `.devcontainer/.data` like the pnpm
and NuGet ones: `GRADLE_USER_HOME` points at `.data/gradle`, and `~/.m2` is a link to `.data/m2`.

## Minecraft modding

`minecraft-dc-image` is loader-agnostic. Fabric Loom, NeoForge and Forge all download the game
through Gradle, so the image only adds what the client needs to start: Mesa, GLFW's X11
dependencies, audio client libraries and a display.

JDK 25 is the default here (21 in `java-dc-image`), because current Loom needs Gradle itself to run
on it. Projects for older game versions that need Gradle on 21 or 17 can switch per shell with
`sdk use java <version>` or pin `org.gradle.java.home`.

Run and debug the client the way the loader documents it — generate the VS Code launch
configurations (Loom: `./gradlew vscode`; NeoForge writes them on project sync) and press F5 on
_Minecraft Client_, or run `./gradlew runClient --debug-jvm` and attach to port 5005. Breakpoints
and hot code replace work either way.

Where the window appears depends on the host:

| Host             | Window                               | Sound | Setup                |
| ---------------- | ------------------------------------ | ----- | -------------------- |
| Anything         | noVNC desktop, forwarded port `6080` | no    | none                 |
| WSL2 with WSLg   | native window on the Windows desktop | yes   | mount `/mnt/wslg`    |
| … and with a GPU | same, hardware-accelerated           | yes   | also pass `/dev/dxg` |

The noVNC desktop renders in software: fine for checking a mod, slow to play. For WSLg, add the
mounts to the instance's `docker-compose.yml`:

```yaml
services:
  devcontainer:
    volumes:
      - /mnt/wslg:/mnt/wslg # window + sound
      - /usr/lib/wsl:/usr/lib/wsl:ro # GPU
    devices:
      - /dev/dxg # GPU
```

(or, without compose, `"mounts": ["source=/mnt/wslg,target=/mnt/wslg,type=bind"]` in
`devcontainer.json`). The image detects the mount in every shell and sets `DISPLAY`, `PULSE_SERVER`
and the GPU library path itself; `DC_DISPLAY=vnc` forces the noVNC desktop back on. Reload the VS
Code window after changing either, so the debugger picks the new environment up.

WSLg notes:

- With more than one GPU, `MESA_D3D12_DEFAULT_ADAPTER_NAME=<part of the adapter name>` in the
  instance's environment picks which one renders; the default is whichever Windows lists first.
- WSLg keeps drawing the Windows arrow over a game that hides its cursor. The image preloads a
  small shim (`wslg-cursor-shim.c`) that works around it; `DC_WSLG_CURSOR_SHIM=0` turns it off.
- WSLg has no pointer lock: the camera stops turning once the (hidden) pointer leaves the window.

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
