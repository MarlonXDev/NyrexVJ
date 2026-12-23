# Known issues matrix

This page joins what `docs/KNOWN_ISSUES.md` says with what the test matrix and the recorded results hold. The table and `tests/hardware/ki_matrix.json` are made by `scripts/ki_matrix.py`, not typed. The script reads every `### KI-n` heading of the list when it runs: numbers may have gaps and there is no upper limit, so a new entry shows up the next time the script runs.

The table is a reading aid. It runs no test and records no result. A status here is only as good as the sentences it was read from, and the sections below say where that is thin.

Commands:

```
python3 scripts/ki_matrix.py                  read the list, print the summary and the warnings
python3 scripts/ki_matrix.py --check          also fail when this page or ki_matrix.json is out of date
python3 scripts/ki_matrix.py --write          rewrite ki_matrix.json and the table below
python3 scripts/ki_matrix.py --blockers       also print what the proposed release rules would block
python3 scripts/ki_matrix.py --annotate       also print GitHub warning annotations
python3 scripts/check_test_matrix.py --write  rewrites TESTING.md, COMPATIBILITY.md and this page together
```

## The table

<!-- ki-matrix:start -->
60 known issues, the numbers are read from `docs/KNOWN_ISSUES.md` when this table is made.

| Status | Entries |
| --- | ---: |
| open | 42 |
| partly fixed | 13 |
| fixed, unconfirmed | 5 |
| confirmed | 0 |
| unclear | 0 |

Without any test: 4. Without an owner: 60. With a hardware or software environment named as never tried: 51. Warnings: 4.

Numbers not in use: 47, 50-52, 54-56, 59, 62, 64-65, 68-71.

| KI | Title | Status | Tests | Hardware | Owner | Evidence |
| --- | --- | --- | --- | --- | --- | --- |
| KI-1 | A video cut short stayed silent without a message (fixed at 0.108.0 for cut test files, damaged files from ... | fixed, unconfirmed | ctest nvj_media_tests; option --video-selftest | windows |  | 0.108.0, 2026-12-04; ADR 0118, docs/TESTING.md; automated 2 of 2 tests have a result |
| KI-2 | No reaction to a monitor being unplugged (two outputs on twin displays no longer both go to the one that is ... | partly fixed | ctest nvj_live_failure_tests, nvj_output_tests; script test_display_hotplug.py; manual M-DISP-1 | display, graphics-card, windows |  | 0.110.0, 2026-12-04; ADR 0117, ADR 0130, docs/SYNC.md; automated 4 of 5 tests have a result |
| KI-3 | A reset of the graphics driver is not handled (a picture that stays black or still is reported when the ... | partly fixed | ctest nvj_gpu_health_tests; manual M-LIVE-7, M-RQ-3 | display, graphics-card, windows |  | 0.110.0, 2026-12-04; ADR 0117, docs/LIVE_RELIABILITY.md, docs/SHADERS.md (+1); automated 1 of 1 tests have a result |
| KI-4 | On Windows a test has only run the program with software OpenGL, never on a graphics card | open | script smoke_run.py; manual M-LIVE-1 | audio-device, display, graphics-card, windows |  | 0.137.0, 2026-12-23; ADR 0123, docs/templates/measurement-report.json; automated 0 of 2 tests have a result |
| KI-5 | `--soak-media` copies files into the data folder | open | none | none found |  | 0.50.0, 2026-11-25 |
| KI-6 | Presets and settings are only partly checked for a newer version | partly fixed | ctest nvj_atomic_write_tests, nvj_compat_formats_tests, nvj_compat_tests | windows |  | 0.109.0, 2026-12-04; ADR 0116, ADR 0126, docs/FORMATS.md (+2); automated 16 of 17 tests have a result |
| KI-7 | `--library-kind 11` selected Favorites instead of Routing, and a wrong value was taken without a message ... | fixed, unconfirmed | script test_library_kind.py | none found |  | 0.108.0, 2026-12-04; ADR 0121; automated 1 of 1 tests have a result |
| KI-8 | HDR video is shown without tone mapping unless you switch it on | open | ctest nvj_color_tests; option --color-selftest | camera, display |  | 0.110.0, 2026-12-04; ADR 0118, ADR 0133, docs/COLOR.md; automated 2 of 2 tests have a result |
| KI-9 | Screen readers do not work with the interface | open | none | screen-reader |  | 0.51.0, 2026-11-25 |
| KI-10 | About 80 sizes stay fixed in pixels, none of them in the five most used dialogs (changed at 0.108.0) | partly fixed | none | none found |  | 0.108.0, 2026-12-04; ADR 0121 |
| KI-11 | A few keys still cannot be changed, and the editors' keys were never tried on a real keyboard | open | ctest nvj_interface_tests, nvj_shortcut_key_tests; option --interface-uitest | keyboard |  | 0.137.0, 2026-12-23; ADR 0122; automated 2 of 3 tests have a result |
| KI-12 | Two Fullscreen buttons on the output page shared one ID (fixed at 0.108.0, and six more pairs of controls ... | fixed, unconfirmed | ctest nvj_id_audit_tests; option --id-audit, --interface-uitest | none found |  | 0.108.0, 2026-12-04; ADR 0121; automated 1 of 1 tests have a result |
| KI-13 | 3D mapping has only been tested against a computer model | open | ctest nvj_spatial_depth_tests, nvj_spatial_tests; option --output-selftest, --stagesim-selftest; manual M-SPATIAL-1, M-SPATIAL-2, M-SPATIAL-5, M-TRANS-4 | display |  | 0.112.0, 2026-12-05; ADR 0045, ADR 0124, ADR 0142 (+1); automated 3 of 3 tests have a result |
| KI-14 | Without a depth buffer surfaces do not hide each other | open | manual M-TRANS-4 | graphics-card |  | 0.112.0, 2026-12-05; ADR 0124, docs/SCENE3D.md |
| KI-15 | There is no HDR output that the system knows about; since 0.121.0 an output window can write a PQ or HLG ... | open | option --color-selftest | graphics-card, windows |  | 0.110.0, 2026-12-04; ADR 0111, ADR 0133, ADR 0157 (+2) |
| KI-16 | Tone mapping and display conversion were compared with a computer model only | open | ctest nvj_color_reference_tests, nvj_color_tests, nvj_hdr_meta_tests; option --color-selftest, --output-selftest; manual M-COLOR-1, M-COLOR-2, M-COLOR-3, M-COLOR-4, M-COLOR-6 | none found |  | 0.110.0, 2026-12-04; docs/HDR_DISPLAY_MEASUREMENT.md, docs/TESTING.md; automated 4 of 5 tests have a result |
| KI-17 | Optical flow was tested on generated clips and software OpenGL only | open | ctest nvj_flow_quality_tests, nvj_flow_tests; script measure_video_quality.py; option --flow-selftest; manual M-FLOW-1, M-FLOW-2, M-FLOW-3, M-FLOW-4 | external-software, graphics-card, windows |  | 0.109.0, 2026-12-04; docs/FLOW.md, docs/TESTING.md; automated 3 of 3 tests have a result |
| KI-18 | A fast fade to black can be read as a scene cut, and borders can show a halo (the fade is kept as motion ... | partly fixed | ctest nvj_flow_quality_tests, nvj_flow_tests; script measure_video_quality.py | none found |  | 0.109.0, 2026-12-04; automated 3 of 3 tests have a result |
| KI-19 | Network streams were tested with generated senders, one program that uses libsrt and a lossy loopback link, ... | open | ctest nvj_stream_tests; script test_srt_peers.py, test_stream_input.py; option --stream-selftest; manual M-NDIIN-2, M-STREAM-1, M-STREAM-2, M-STREAM-3, M-STREAM-4, M-STREAM-5 (+3) | camera, external-software, graphics-card, second-computer, windows |  | 0.112.0, 2026-12-05; ADR 0139, docs/STREAMS.md, docs/TESTING.md; automated 5 of 5 tests have a result |
| KI-20 | Passwords and passphrases of stream addresses are kept in a separate file in plain text | partly fixed | ctest nvj_redact_report_tests, nvj_redact_tests, nvj_stream_output_tests, nvj_stream_tests; script test_collab_ws.py, test_stream_input.py, test_stream_output.py; option --collab-selftest; manual M-COL-3 | windows |  | 0.112.0, 2026-12-05; ADR 0116, ADR 0125, ADR 0141 (+1); automated 11 of 11 tests have a result |
| KI-21 | A listener opens a port on all network addresses | partly fixed | ctest nvj_collab_security_tests, nvj_redact_report_tests, nvj_stream_tests; script test_collab_tls.py, test_collab_wire.py, test_collab_ws.py, test_stream_input.py | display, second-computer, windows |  | 0.112.0, 2026-12-05; ADR 0116, ADR 0141, docs/API.md (+1); automated 10 of 10 tests have a result |
| KI-22 | The real NDI runtime was never loaded, and NDI 6 is not proven | open | ctest nvj_ndi_receive_tests, nvj_ndi_tests, nvj_ndi_v3_tests; option --output-selftest; manual M-NDIIN-2, M-STREAM-4, M-STREAM-5 | external-software, second-computer |  | 0.112.0, 2026-12-05; docs/DEPENDENCIES.md, docs/STREAMS.md, docs/TESTING.md; automated 4 of 4 tests have a result |
| KI-23 | The picture conversion wrote up to 28 bytes past the end of its buffer (found and fixed at 0.55.0) | fixed, unconfirmed | ctest nvj_picture_convert_tests, nvj_plugin_tests; script test_stream_input.py | camera |  | 0.55.0, 2026-11-26; docs/STREAMS.md; automated 5 of 6 tests have a result |
| KI-24 | A person who is in the picture while the background is learned, or who stands still for minutes, becomes part ... | open | ctest nvj_person_tests; script measure_video_quality.py | camera |  | 0.109.0, 2026-12-04; automated 2 of 2 tests have a result |
| KI-25 | The method finds everything that differs from the background, not people, and a camera that sees changing ... | open | ctest nvj_person_tests | camera |  | 0.109.0, 2026-12-04; automated 1 of 1 tests have a result |
| KI-26 | The mask follows the camera picture, not the layer (real transparency since 0.109.0 with Person Cutout) | partly fixed | option --person-selftest | camera |  | 0.109.0, 2026-12-04 |
| KI-27 | Person detection was only run with computer-made pictures | open | ctest nvj_person_tests; script measure_video_quality.py; option --person-selftest; manual M-PERSON-1, M-PERSON-2, M-PERSON-3, M-PERSON-4 | camera, external-software, graphics-card, windows |  | 0.109.0, 2026-12-04; docs/TESTING.md; automated 2 of 2 tests have a result |
| KI-28 | The hardware swap group is opt-in for one output window, genlock is not controlled, and nothing about them or ... | open | ctest nvj_beat_clock_tests, nvj_failover_tests, nvj_frame_lock_tests, nvj_frame_pacing_tests (+9); script test_genlock_evaluate.py; option --gpu-diag-selftest, --output-selftest; manual M-GENLOCK-1, M-GENLOCK-2, M-GENLOCK-3, M-GENLOCK-4, M-GENLOCK-5, M-GENLOCK-6 (+6) | display, graphics-card, second-computer, windows |  | 0.121.0, 2026-12-08; ADR 0051, ADR 0140, docs/GENLOCK.md (+1); automated 18 of 18 tests have a result |
| KI-29 | The Unreal plugin has never been compiled on any engine version, platform or compiler, and no picture round ... | open | ctest nvj_control_tests, nvj_unreal_core_tests, nvj_unreal_link_tests, nvj_unreal_session_tests; script check_unreal_plugin.py, test_package_unreal_plugin.py, test_unreal_link.py; manual M-UNREAL-1, M-UNREAL-2, M-UNREAL-3, M-UNREAL-4, M-UNREAL-5, M-UNREAL-6 | external-software, graphics-card, windows |  | 0.121.0, 2026-12-08; ADR 0139, docs/TESTING.md, docs/UNREAL.md; automated 11 of 12 tests have a result |
| KI-30 | The AI model finds the most prominent object, not people, and it was only run on one Linux machine with ... | open | ctest nvj_person_model_tests; manual M-PERSON-5, M-PERSON-6, M-PERSON-7 | camera, external-software, graphics-card, windows |  | 0.109.0, 2026-12-04; ADR 0086, docs/PERSON.md, docs/TESTING.md; automated 1 of 1 tests have a result |
| KI-31 | The network output was only run against FFmpeg and a test server on one computer, the SDI output (since ... | partly fixed | ctest nvj_stream_output_tests; script test_srt_peers.py, test_stream_output.py; manual M-STREAMOUT-1, M-STREAMOUT-2, M-STREAMOUT-3, M-STREAMOUT-4, M-STREAMOUT-5, M-STREAMOUT-6 | display, external-software, graphics-card, second-computer |  | 0.137.0, 2026-12-23; ADR 0087, ADR 0139, ADR 0159 (+3); automated 5 of 5 tests have a result |
| KI-32 | Linear light composition changes the look, covers only the layers of a deck, and was measured on a software ... | open | option --color-selftest | display, graphics-card |  | 0.110.0, 2026-12-04; ADR 0088, ADR 0111, ADR 0133 (+1) |
| KI-33 | Trails and Hue Feedback fade by a number per frame unless a switch is on, so their trails are four times ... | open | option --shader-selftest; manual M-FBK-2 | graphics-card |  | 0.112.0, 2026-12-05; ADR 0118, ADR 0128, ADR 0143 (+2) |
| KI-34 | Undo covers the composition only and is forgotten when the program closes (a moved feedback effect starts ... | partly fixed | ctest nvj_edit_history_tests; option --output-selftest, --shader-selftest | none found |  | 0.109.0, 2026-12-04; ADR 0090, ADR 0118, ADR 0126 (+1); automated 1 of 2 tests have a result |
| KI-35 | The WebSocket stream is not encrypted, a web page of another address can use it only when its origin is ... | open | ctest nvj_ws_origin_tests, nvj_ws_tests; script test_collab_tls.py, test_collab_ws.py | external-software, second-computer |  | 0.112.0, 2026-12-05; ADR 0091, ADR 0125, ADR 0141 (+1); automated 5 of 5 tests have a result |
| KI-36 | The blend of an effect was only checked with a software renderer, and two computers need the same version | open | ctest nvj_effect_catalog_tests, nvj_netsync_tests; option --shader-selftest | graphics-card |  | 0.137.0, 2026-12-23; ADR 0092, ADR 0128, docs/EFFECT_CATALOG.md (+1); automated 5 of 5 tests have a result |
| KI-37 | ResoPort lists what it does not understand, but it was read from two real Resolume files only and never run ... | open | ctest nvj_resoport_automation_tests, nvj_resoport_check_cli, nvj_resoport_check_cli_refused, nvj_resoport_check_tests (+5); option --interface-uitest; manual M-RP-1, M-RP-10, M-RP-11, M-RP-2, M-RP-3, M-RP-4 (+5) | external-software, windows |  | 0.111.0, 2026-12-04; ADR 0093, ADR 0094, ADR 0099 (+11); automated 10 of 10 tests have a result |
| KI-38 | The StageLinq listener was never run against a real Denon device | open | ctest nvj_dj_sync_tests, nvj_stagelinq_tests; script test_stagelinq_anonymise.py; option --interface-uitest; manual M-STAGELINQ-1, M-STAGELINQ-2, M-STAGELINQ-5 | external-software, windows |  | 0.111.0, 2026-12-04; ADR 0095, ADR 0112, ADR 0138 (+2); automated 4 of 4 tests have a result |
| KI-39 | A video decoded in software on a computer whose test table shows hardware decoding (fixed at 0.102.1, not ... | fixed, unconfirmed | ctest nvj_media_path_tests, nvj_media_tests; manual M-FF-10, M-FF-7 | graphics-card, windows |  | 0.110.0, 2026-12-04; ADR 0096, ADR 0132; automated 3 of 3 tests have a result |
| KI-40 | The layer strip and the layer transition were only seen with software OpenGL | open | ctest nvj_layer_controls_tests; option --interface-uitest, --mix-selftest; manual M-LS-1 | display, graphics-card |  | 0.112.0, 2026-12-05; ADR 0098, ADR 0128, docs/MIXER.md (+1); automated 0 of 1 tests have a result |
| KI-41 | The sync plugin interface and the Link bridge ran only against the Link SDK and process peers on one ... | open | ctest nvj_dj_sync_tests, nvj_link_bridge_isolated_tests, nvj_link_bridge_setup_tests, nvj_link_bridge_tests (+3); script link_real_peer.py; option --plugin-selftest; manual M-LB-1, M-LB-2, M-PLG-1 | second-computer, windows |  | 0.134.0, 2026-12-16; ADR 0097, ADR 0103, ADR 0104 (+4); automated 5 of 9 tests have a result |
| KI-42 | The calmer default layout was only seen on a virtual screen | open | option --interface-uitest; manual M-UI-13 | display, windows |  | 0.50.0, 2026-11-25; ADR 0100 |
| KI-43 | Zero copy is not built; since 0.121.0 an opt-in Windows route keeps NVIDIA hardware pictures on the card with ... | open | ctest nvj_media_path_tests, nvj_media_tests, nvj_zero_copy_tests; option --video-selftest; manual M-FF-10, M-FF-11, M-FF-12, M-FF-2, M-FF-8, M-FF-9 | graphics-card, windows |  | 0.110.0, 2026-12-04; ADR 0076, ADR 0102, ADR 0132 (+2); automated 4 of 4 tests have a result |
| KI-44 | A soak run cannot tell a black or frozen picture from a good one (it can on software OpenGL since 0.110.0, ... | partly fixed | ctest nvj_frame_watch_tests; script release_gate.py, smoke_run.py, test_release_gate.py, test_soak_watch.py; manual M-LIVE-2, M-LIVE-3, M-LIVE-4, M-LIVE-5, M-LIVEFAIL-1 | display, graphics-card, windows |  | 0.110.0, 2026-12-04; ADR 0130, ADR 0131, docs/LIVE_RELIABILITY.md; automated 4 of 6 tests have a result |
| KI-45 | Video effects from plugins never ran on a graphics card, so the delay and the cost there are not known; since ... | open | ctest nvj_plugin_tests; option --plugin-selftest; manual M-PLG-2, M-PLG-3 | graphics-card, windows |  | 0.111.0, 2026-12-04; ADR 0105, ADR 0136, ADR 0156 (+1); automated 2 of 2 tests have a result |
| KI-46 | The Mixxx bridge ran with a real Mixxx 2.4.0 only headless on Linux, with a stand-in for the MIDI port and no ... | open | ctest nvj_linux_midi_tests, nvj_mixxx_bridge_script, nvj_mixxx_diag_tests, nvj_mixxx_e2e_tests (+4); script mixxx_real_session.py; manual M-MIX-1, M-MIX-2, M-MIX-3, M-MIX-4 | audio-device, external-software, windows |  | 0.111.0, 2026-12-04; ADR 0075, ADR 0138, docs/MIXXX.md (+1); automated 4 of 9 tests have a result |
| KI-48 | ResoPort says that a .pack or .avc2 file is not supported, imports from a plain zip, tar or tar.xz with one ... | open | ctest nvj_resoport_inspect_cli, nvj_resoport_inspect_cli_refused, nvj_resoport_pack_tests; script check_i18n.py; manual M-RPK-1, M-RPK-2, M-RPK-3, M-RPK-4, M-RPK-5, M-RPK-6 | graphics-card, windows |  | 0.121.0, 2026-12-08; ADR 0108, ADR 0135, docs/RESOPORT_PACK.md; automated 32 of 45 tests have a result |
| KI-49 | Dolby Vision and HDR10+ are only detected and reported, not played back, and the colour tags were checked ... | partly fixed | ctest nvj_color_reference_tests, nvj_hdr_meta_tests; option --color-selftest | camera, external-software |  | 0.110.0, 2026-12-04; docs/COLOR.md; automated 2 of 3 tests have a result |
| KI-53 | SRT encryption: a wrong passphrase now gets a hint when the program calls and nothing when it listens, and an ... | open | ctest nvj_stream_tests; script test_srt_peers.py, test_stream_input.py, test_stream_output.py; manual M-STREAM-8 | none found |  | 0.112.0, 2026-12-05; ADR 0139, docs/STREAMS.md, docs/STREAM_OUTPUT.md; automated 8 of 8 tests have a result |
| KI-57 | Slit Scan is only sharp with a feedback picture of the full size, which the default budget gives up to eight ... | open | option --shader-selftest; manual M-KEY-3 | graphics-card |  | 0.112.0, 2026-12-05; ADR 0119, ADR 0143, docs/TESTING.md |
| KI-58 | The audio effects were never heard on a sound device, a change by a hand control is heard about one output ... | partly fixed | ctest nvj_clip_audio_control_tests, nvj_clip_audio_fx_tests, nvj_clip_audio_tests, nvj_timeline_tests; manual M-CA-3, M-CA-4 | audio-device, graphics-card |  | 0.111.0, 2026-12-04; ADR 0092, ADR 0120, ADR 0137 (+3); automated 4 of 6 tests have a result |
| KI-60 | In the Events window the global Undo, Redo, Copy and Paste keys also fire | open | none | none found |  | 0.108.0, 2026-12-04; ADR 0122 |
| KI-61 | No baseline run and no regression limit: a release that got slower is not stopped by the gates | open | script check_release.py, release_gate.py, test_release_gate.py; manual M-KIM-1, M-KIM-2 | graphics-card |  | 0.110.0, 2026-12-04; ADR 0123, ADR 0131; automated 3 of 3 tests have a result |
| KI-63 | Collaboration has built-in TLS only with OpenSSL 3 on the computer, its limits are per address and per ... | open | ctest nvj_collab_net_tests, nvj_collab_security_tests, nvj_collab_tests, nvj_tunnel_tests; script test_collab_builtin_tls.py, test_collab_tls.py, test_collab_wire.py; option --collab-selftest | external-software, second-computer, windows |  | 0.121.0, 2026-12-08; ADR 0125, ADR 0141, ADR 0146 (+2); automated 7 of 7 tests have a result |
| KI-66 | A frame longer than 0.1 seconds leaves a feedback trail brighter than the clock says, the fade by time of ... | open | ctest nvj_fade_independence_tests; script measure_perf_matrix.py; option --perf-selftest, --shader-selftest; manual M-KEY-2, M-PERF-1, M-PERF-2 | graphics-card |  | 0.112.0, 2026-12-05; ADR 0128, ADR 0143, docs/TESTING.md; automated 3 of 3 tests have a result |
| KI-67 | On a transparent 3D layer 17 of 92 effects still put light or copies of the object into the empty area (48 ... | open | ctest nvj_alpha3d_tests, nvj_translucent_order_tests; option --scene-selftest; manual M-ALPHA-1, M-ALPHA-2, M-ALPHA-3, M-ALPHA-4, M-TRANS-1, M-TRANS-2 (+1) | graphics-card |  | 0.113.0, 2026-12-05; ADR 0129, ADR 0153, docs/SCENE3D.md (+1); automated 2 of 2 tests have a result |
| KI-72 | A Link or plugin sync peer outside 40 to 240 BPM is followed at half or double tempo since 0.134.0; this was ... | open | ctest nvj_dj_sync_tests, nvj_link_tests; script link_real_peer.py | none found |  | 0.134.0, 2026-12-16; ADR 0138, ADR 0169; automated 4 of 4 tests have a result |
| KI-73 | With 16 layers a full comparison of a filled sixteen deck show in a shared session takes 60 to 75 ms, the ... | open | option --collab-selftest | none found |  | 0.127.0, 2026-12-11; ADR 0168 |
| KI-74 | Glass in a 3D scene bends a picture of the screen, so it does not see other layers of a shared world, other ... | open | ctest nvj_material_tests; option --scene-selftest; manual M-GLASS-1, M-GLASS-2 | none found |  | 0.135.0, 2026-12-17; ADR 0170; automated 0 of 1 tests have a result |
| KI-75 | The new look of 3D scenes was only seen with software OpenGL, its cost on a graphics card is not known, and ... | open | ctest nvj_scene_look_tests, nvj_text_mesh_tests; option --scene-selftest | graphics-card |  | 0.137.0, 2026-12-23; ADR 0172; automated 0 of 2 tests have a result |

### Warnings

- KI-5 (no-test): no test is assigned: the entry names no ctest test, no test script, no self test option and no id of the test matrix
- KI-9 (no-test): no test is assigned: the entry names no ctest test, no test script, no self test option and no id of the test matrix
- KI-10 (no-test): no test is assigned: the entry names no ctest test, no test script, no self test option and no id of the test matrix
- KI-60 (no-test): no test is assigned: the entry names no ctest test, no test script, no self test option and no id of the test matrix

### Release blockers under the proposed rules

Rules in effect: blocking statuses unclear; must be confirmed none; a failed hardware result blocks: yes; a hardware gate without a passed result blocks: no.

No entry would block a release under these rules today.

<!-- ki-matrix:end -->

## What the columns mean

| Column | Source |
| --- | --- |
| Status | Derived, see the next section. |
| Tests | ctest names, test scripts, self test options and ids of `tests/hardware/matrix.json` that the entry names. A range such as `M-FLOW-1` to `M-FLOW-4` is expanded. Test ids are added for every ctest name and script that the test matrix lists. |
| Hardware | What the entry says was never tried (graphics card, Windows, projector, camera, second computer and so on), or the list given by hand. `none found` means no such sentence was found, not that no hardware is needed. |
| Owner | Only what `tests/hardware/ki_overrides.json` says. Empty means nobody is named. |
| Evidence | The version the entry was last walked through at and its changelog date, the documents and decisions it links, and how many linked tests have a recorded result. |

## Status

| Status | Meaning |
| --- | --- |
| open | The title has no marker of a fix or a change. |
| partly fixed | The title names a change or a date since which it is better, or the entry lists what is still open. |
| fixed, unconfirmed | The title says fixed and nothing confirms it on the hardware that matters. |
| confirmed | Every hardware test the entry links has a passed result from a real machine, or the maintainer entered evidence by hand. |
| unclear | The text contradicts itself or the results do. The reason is stored next to the status. |

The order of the rules: a status set by hand in `ki_overrides.json` wins, and needs a reason. Otherwise the section the entry is in must be Open. Then the title decides (a fix in parentheses, a change marker, the list of what is still open), then the fields. A hardware result then changes the picture: a failed hardware result next to an entry that says it is better makes it unclear, and passed results for all linked hardware tests next to an entry that does not say fixed make it unclear too, because nobody decided what that means.

`confirmed` is never set from text alone. Software OpenGL, a virtual machine, an automated run, a result without a tester or without a log or link are not hardware evidence, the same rule `scripts/check_test_matrix.py` applies to the test table. At the time this page was written no entry is confirmed, because `tests/hardware/results.json` holds no hardware result.

Known limits of the text reading: an entry whose title carries no marker stays open even if the entry body describes a partial fix (KI-2, 3, 8, 20, 21 and 33 are candidates for a status by hand). A test named in an entry is a link, not proof that the test covers the problem: KI-44 counts as assigned because it names `scripts/release_gate.py` and `scripts/smoke_run.py`, which test the tooling around it, not the Windows run itself.

## Tests and what is checked about them

An entry is assigned a test when it names at least one of: a ctest test that `CMakeLists.txt` registers, a script under `scripts/` that exists, a self test option that `src/main.cpp` parses, or a test id of the matrix. Helper programs that are built but not registered as tests, and tools that are not tests, do not count.

| Finding | Level | Effect |
| --- | --- | --- |
| A heading without a number, a heading without a title, a number used twice | error | `ki_matrix.py`, `check_test_matrix.py` and the CI step that runs it fail |
| A ctest name, test id, script or self test option that does not exist | error | the same |
| A hand input that is malformed, names a missing entry or a missing test, or claims `confirmed` without evidence | error | the same |
| The table here or `ki_matrix.json` is out of date | error | run `python3 scripts/ki_matrix.py --write` |
| An entry without any test | warning | printed, and a GitHub annotation when `GITHUB_ACTIONS` is set; never fails |
| A status that is unclear, a linked test whose newest result failed, a link to a file that does not exist | warning | the same |
| A test the entry names that is not in the test matrix | info | listed in `ki_matrix.json` |

A warning for a missing test can be answered in two ways: add the test reference to the entry, or write a reason into `noTestReason` in `ki_overrides.json` when nothing can be run (a screen reader, for example). The reason stays visible as an info line.

## Hand inputs

`tests/hardware/ki_overrides.json` holds what cannot be read from the text. Nothing is filled in for the maintainer; the file starts empty. Per entry (`ki` is the number):

| Key | Meaning |
| --- | --- |
| `owner` | Who looks after the entry. |
| `status` and `reason` | A status chosen by hand. The reason is required. |
| `evidence` | `version`, `date` and `reference` (a link or a file in the repository). Required for `confirmed`. |
| `tests` | Extra tests that cover the entry but are not named in its text. They must exist. |
| `noTestReason` | Why no test can exist. Turns the warning into an info line. |
| `hardware` | The hardware list, replacing the one read from the text. |
| `blocksRelease` | The entry blocks a release until it is confirmed (rule R4). |

The `releaseRules` block of the same file holds the proposal below.

## Release blockers (proposal)

These rules are a proposal. They are stored in `ki_overrides.json` and printed by `python3 scripts/ki_matrix.py --blockers`. They block nothing by default.

| Rule | Blocks when |
| --- | --- |
| R1 | an entry has a status listed in `blockingStatuses` (default: unclear) |
| R2 | an entry listed in `requireConfirmed` is not confirmed (default: none listed) |
| R3 | a linked hardware test has a newest result that failed (default: on) |
| R4 | an entry marked `blocksRelease` is not confirmed |
| R5 | an entry links a hardware gate of `gates.json` that has no passed hardware result (default: off) |

`scripts/check_release.py` has the switch:

```
python3 scripts/check_release.py --ki-blockers off    do not look at the list
python3 scripts/check_release.py --ki-blockers warn   print the blockers, change nothing (default)
python3 scripts/check_release.py --ki-blockers fail   the blockers and the hard errors fail the check
```

Whether to turn `fail` on, and for which rules, was decided in ADR 0131 (closed 2026-12-05): `fail` stays off until real numbers exist. `scripts/test_ki_matrix.py` is a step of the Linux job in `build.yml`.

## Quality gates that use the same evidence rules

- The picture watch of the soak run (black picture, frozen picture, watchdog stall, recovery time and the cost of the watch itself) is evaluated by `scripts/release_gate.py` as gate `G-PICTURE`. In the profiles smoke and soak it is shown and not judged. In `hardware-release` it is judged and required: a report without picture watch data, with the watch switched off, with injected faults or with too few samples does not pass. The limits are in the `picture` block of `tests/hardware/gates.json` and are proposals.
- `scripts/measure_perf_matrix.py summarize` lists the picture watch numbers per cell next to the P95 and P99 work times. A cell without those numbers is named as such.
- A stored baseline is compared only when it comes from the same renderer, meaning the same graphics card name, class, resolution, frame rate, scenario, clips and effects. Another card gives `not comparable`, never a number. `--any-renderer` restores the older rule for a deliberate comparison between cards. `--baseline-dir tests/hardware/baselines` picks the newest matching report in a folder, and when none matches the baseline gate is `not run`.
- A baseline stored in `tests/hardware/baselines/` must come from a real graphics card (class `gpu-reported`, finished, with a card name). `scripts/check_release.py` fails on a software baseline. No such baseline exists today, so every baseline comparison is `not run` until someone records one on a real card.

## What the table does not show

- No hardware result is recorded for any entry, so the confirmed count is 0 and stays 0 until a person runs a hardware test and enters it.
- Windows and graphics card behaviour is not measured by anything here.
- The hardware column is a text heuristic. It misses what the entry words differently and may name hardware the entry only mentions in passing.
- Owners are empty on purpose.
- The status of an entry never says that a bug is gone. It says what the text and the recorded results support.
