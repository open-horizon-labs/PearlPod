# Sources and licenses

Board display/touch support derives from the FakePod project attachment recorded in docs/HARDWARE.md. Preserve component license files and upstream notices.

Vendored decoder/image headers preserve their own license text: minimp3 from https://github.com/lieff/minimp3; dr_flac and dr_wav from https://github.com/mackron/dr_libs; stb_image from https://github.com/nothings/stb. Managed components are pinned by dependencies.lock: ESP-IDF v6.1.1, LVGL 8.4.0 and Espressif touch support. Consult each dependency’s included license before redistribution.

Artwork under theme-packs/ was generated with OpenAI image generation for this personal project, inspired by the user’s Sample soundtrack and Sample collection request. It is not official franchise artwork. PNG sources have fixed-size RGB565 derivatives for the card; no character artwork is compiled into firmware.

- `main/wifi_policy.h` adapts T-Dongle strongest-network selection with hysteresis, copyright 2026 白一百 baiyibai, MIT; the complete notice is in `licenses/tdongle-MIT.txt`. roon-knob scan/portal patterns informed the independent implementation; no roon-knob source or stored credentials were copied. Exact reference commits are recorded in `docs/WIFI-EXECUTION.md`.

- `shared/embedded-services/components/tomlc17`: CK Tan’s TOML parser, pinned at 8d3766ddafa6515417f4885ae6878ef69fac401e, MIT notice in `licenses/tomlc17-MIT.txt`. Local changes limit bracket/brace nesting to six for bounded ESP32 recursion and cast a uint32_t printf argument to unsigned for Xtensa ABI portability. The obsolete tomlc99 version was inspected and replaced by its successor before implementation.

Public packs contain original palettes and greetings; neutral synthetic image fixtures exercise parser/allocation tests. Personal character artwork is excluded from public source and packages.

Shared device-service implementations and their donor notices are maintained in the private pinned `shared/embedded-services` submodule. See [docs/SHARED-SERVICES.md](docs/SHARED-SERVICES.md) for access requirements, ownership and retained product behavior. Compatibility headers preserve existing firmware names without keeping duplicate implementations.

`vendor/sonic/` preserves Book Reader Thingee’s pinned Sonic sources by Bill Cox. The original Apache-2.0 license and exact upstream revision are included in that directory. Sonic changes spoken-audio tempo while preserving pitch.

`vendor/minimp3_ex.h` is the matching CC0 minimp3 indexed callback/seek extension, reused from the Thingee donor alongside the identical `minimp3.h`. PearlPod makes the indexed extension’s existing I/O buffer constant overridable so the firmware can bound time spent in a single card refill. Both preserve upstream license notices. The firmware uses its actual sample-indexed seek for MP3 books and episodes.
