# Static GDExtension Module (`static-gdext`)

Nintendo Switch Homebrew (`libnx`) does not support dynamic library loading (`dlopen`), GDExtensions cannot be loaded as `.so` / `.dll` shared libraries at runtime. Instead, `static-gdext` acts as a Godot module that statically links prebuilt `.a` archives and auto-generates `register_types.cpp` at build time.

## How It Works

During SCons compilation (`static-gdext/SCsub`), the module scans `STATIC_EXT_DIR` (configured in `config` or passed via `static_ext_dir=...`) for `*.json` metadata files paired with matching `lib<lib>.a` archives.

For each detected extension, it automatically:
1. Generates `register_types.cpp` declaring the `extern "C"` entry symbol and registering it via `GDExtensionManager::get_singleton()->load_extension_from_function(...)` at `MODULE_INITIALIZATION_LEVEL_SERVERS`.
2. Prepends `STATIC_EXT_DIR` to `LIBPATH` and links `lib<lib>.a`.
3. Passes `-Wl,-u,<entry_symbol>` to the linker so the entry point is preserved during static linking.

## Directory & Metadata Format

Place your compiled `aarch64` static archive (`lib<name>.a`) and a `<name>.json` descriptor inside `STATIC_EXT_DIR`:

```text
<STATIC_EXT_DIR>/
├── libgodot_rapier2d.switch.arm64.a
└── godot_rapier2d.json
```

### Example `<name>.json`

```json
{
  "lib": "godot_rapier2d.switch.arm64",
  "entry_symbol": "rapier_2d_init",
  "gdextension_path": "libgodot://godot_rapier2d.switch.arm64"
}
```

- **`lib`**: Base name of the static library without the `lib` prefix and `.a` extension (`lib<lib>.a`).
- **`entry_symbol`**: The `extern "C"` initialization function exported by the extension.
- **`gdextension_path`** *(optional)*: URI path matching the `.gdextension` file in your Godot project (defaults to `libgodot://core/<lib>`).

## Building

1. Set `STATIC_EXT_DIR` in `config` (defaults to `${ROOT_DIR}/../godot-static-switch/build/godot_rapier2d`).
2. Run `./build.sh godot` (or `./build.sh all`) to compile and link the static extensions into the Switch export templates.

> **Note:** If `STATIC_EXT_DIR` does not exist or contains no matching `.json` + `.a` pairs, `static-gdext` cleanly builds as an empty stub module without breaking standard GDScript-only builds.
