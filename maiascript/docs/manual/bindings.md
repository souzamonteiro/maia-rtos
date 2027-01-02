# MaiaScript module bindings

Generated with `python3 maiascript/docs/manual/bindings.py`. CI uses `--check`.
The table compares literal symbol names in source. It excludes compiler helpers
and C APIs outside the module interface. An entry does not prove signature
compatibility, successful execution or availability in every firmware build.
Application declarations are direct externs, independent of imports.

Of 54 native service names, 54 occur in the library
and 54 have a desktop hook. See the [application guide](03-applications.md)
for simulated behavior. VM cycles count instructions. Display sync is a no-op. VM file
access uses --notes, --sd or --sd-ro. Persistent settings use --kv or --kv-ro.
VM argument checks serve the pointer self-test.

| Symbol | Library extern | App extern | Native source | VM hook |
| --- | --- | --- | --- | --- |
| `cycles` | yes | — | Loader | yes |
| `delay_ms` | yes | — | Loader | yes |
| `display_sync` | yes | — | Loader, Compatibility | yes |
| `draw_button` | yes | — | Compatibility | yes |
| `draw_line` | yes | — | Compatibility | yes |
| `draw_rect` | yes | — | Compatibility | yes |
| `draw_text` | yes | — | Compatibility | yes |
| `draw_window` | yes | — | Compatibility | yes |
| `fill_rect` | yes | — | Loader, Compatibility | yes |
| `free` | yes | — | Loader | yes |
| `host_app_quit` | yes | — | Compatibility | yes |
| `host_app_run` | yes | — | Compatibility | yes |
| `host_bind_button` | yes | — | Compatibility | yes |
| `host_bind_interval` | yes | — | Compatibility | yes |
| `host_bind_key` | yes | — | Compatibility | yes |
| `host_bind_pointer` | yes | — | Compatibility | yes |
| `host_bind_tick` | yes | — | Compatibility | yes |
| `host_fs_exists` | yes | — | Tab5 FS | yes |
| `host_fs_list_count` | yes | — | Tab5 FS | yes |
| `host_fs_list_item_is_dir` | yes | — | Tab5 FS | yes |
| `host_fs_list_item_name` | yes | — | Tab5 FS | yes |
| `host_fs_read_into` | yes | — | Tab5 FS | yes |
| `host_fs_read_text` | yes | — | Tab5 FS | yes |
| `host_fs_remove` | yes | — | Tab5 FS | yes |
| `host_fs_write_text` | yes | — | Tab5 FS | yes |
| `host_has_arg` | yes | — | Loader | yes |
| `host_kv_contains_text` | yes | — | Tab5 KV | yes |
| `host_kv_delete_text` | yes | — | Tab5 KV | yes |
| `host_kv_free_text` | yes | — | Tab5 KV | yes |
| `host_kv_get_text` | yes | — | Tab5 KV | yes |
| `host_kv_last_get_error` | yes | — | Tab5 KV | yes |
| `host_kv_set_text` | yes | — | Tab5 KV | yes |
| `malloc` | yes | — | Loader | yes |
| `memcmp` | yes | — | Loader | yes |
| `memcpy` | yes | — | Loader | yes |
| `memmove` | yes | — | Loader | yes |
| `memset` | yes | — | Loader | yes |
| `millis` | yes | — | Loader | yes |
| `play_beep` | yes | — | Loader | yes |
| `powf` | yes | — | Compatibility | yes |
| `print` | yes | — | Loader | yes |
| `print_int` | yes | — | Loader | yes |
| `printf` | yes | — | Loader | yes |
| `println` | yes | — | Loader | yes |
| `puts` | yes | — | Loader | yes |
| `rdcycle` | yes | — | Loader | yes |
| `sleep_ms` | yes | — | Loader | yes |
| `strcmp` | yes | — | Loader | yes |
| `strlen` | yes | — | Loader | yes |
| `strncmp` | yes | — | Loader | yes |
| `strncpy` | yes | — | Loader | yes |
| `touch_poll` | yes | — | Compatibility | yes |
| `touch_x` | yes | — | Compatibility | yes |
| `touch_y` | yes | — | Compatibility | yes |
