#!/usr/bin/env bash
set -Eo pipefail

part="${1:-all}"
RUNNER_TEMP="${RUNNER_TEMP:-${TMPDIR:-/tmp}}"
export RUNNER_TEMP
export TMPDIR="$RUNNER_TEMP"

if [ -n "${FFMPEG_SDK:-}" ]; then
  export LD_LIBRARY_PATH="$PWD/build/ffmpeg"
fi
export NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-data"

failed=()
note_failure() {
    local code=$?
    local command="$1"
    printf '::error title=Self test failed::%s (exit code %s)\n' "$command" "$code"
    failed+=("$command (exit code $code)")
    find "$RUNNER_TEMP" -path '*/recovery/crash-report.txt' -newer "$started_file" -print0 2>/dev/null | while IFS= read -r -d '' report; do
        printf '%s\n' "--- $report"
        cat "$report"
        if nm --defined-only build/NyrexVJ > "$RUNNER_TEMP/symbols.txt" 2>/dev/null; then
            python3 scripts/crash_places.py "$report" "$RUNNER_TEMP/symbols.txt" || true
        fi
    done
    touch "$started_file"
}
started_file="$(mktemp)"
trap 'note_failure "$BASH_COMMAND"' ERR

run_part1() {
    build/NyrexVJ --check-shaders
    build/NyrexVJ --live-selftest
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-example
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-legacy
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-example-sync
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat11
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat12
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat12-sync
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-example-effect
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat13-effect
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-example --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-legacy --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-example-sync --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat11 --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat12 --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat12-sync --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-example-effect --plugin-isolated
    build/NyrexVJ --plugin-selftest build/plugins/nyrexvj-compat13-effect --plugin-isolated
    NYREXVJ_NDI_LIB="$PWD/build/fake_ndi.so" build/NyrexVJ --output-selftest
    NYREXVJ_REQUIRE_VIDEO="${FFMPEG_SDK:+1}" NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-color" build/NyrexVJ --fresh --no-update-check --no-welcome --color-selftest tests/data --bench-out "$RUNNER_TEMP/color.json"
    test -s "$RUNNER_TEMP/color.json"
    NYREXVJ_REQUIRE_VIDEO="${FFMPEG_SDK:+1}" NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-flow" build/NyrexVJ --fresh --no-update-check --no-welcome --flow-selftest tests/data --bench-out "$RUNNER_TEMP/flow.json"
    test -s "$RUNNER_TEMP/flow.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-person" build/NyrexVJ --fresh --no-update-check --no-welcome --person-selftest --bench-out "$RUNNER_TEMP/person.json"
    test -s "$RUNNER_TEMP/person.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-pixelmap" build/NyrexVJ --fresh --no-update-check --no-welcome --pixelmap-selftest --bench-out "$RUNNER_TEMP/pixelmap.json"
    test -s "$RUNNER_TEMP/pixelmap.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-stagesim" build/NyrexVJ --fresh --no-update-check --no-welcome --stagesim-selftest --bench-out "$RUNNER_TEMP/stagesim.json"
    test -s "$RUNNER_TEMP/stagesim.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-stagetool" build/NyrexVJ --fresh --no-update-check --no-welcome --stagetool-selftest --bench-out "$RUNNER_TEMP/stagetool.json"
    test -s "$RUNNER_TEMP/stagetool.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-djshow" build/NyrexVJ --fresh --no-update-check --no-welcome --djshow-selftest --bench-out "$RUNNER_TEMP/djshow.json"
    test -s "$RUNNER_TEMP/djshow.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-collab" build/NyrexVJ --fresh --no-update-check --no-welcome --collab-selftest --bench-out "$RUNNER_TEMP/collab.json"
    test -s "$RUNNER_TEMP/collab.json"
    python3 -B scripts/test_collab_wire.py build/nvj_collab_serve --output "$RUNNER_TEMP/collab-wire.json"
    python3 -B scripts/test_collab_builtin_tls.py build/nvj_collab_serve --output "$RUNNER_TEMP/collab-builtin-tls.json"
    test -s "$RUNNER_TEMP/collab-wire.json"
    python3 -B scripts/test_collab_ws.py build/NyrexVJ --output "$RUNNER_TEMP/collab-ws.json"
    test -s "$RUNNER_TEMP/collab-ws.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-modal" build/NyrexVJ --fresh --no-update-check --no-welcome --audio-demo --modal-selftest --bench-out "$RUNNER_TEMP/modal.json"
    test -s "$RUNNER_TEMP/modal.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-api" build/NyrexVJ --fresh --no-update-check --no-welcome --api-selftest
    build/NyrexVJ --shader-selftest
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-generators" build/NyrexVJ --fresh --no-update-check --no-welcome --generator-selftest 5 --bench-out "$RUNNER_TEMP/generators.json"
    test -s "$RUNNER_TEMP/generators.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-gpuparticles" build/NyrexVJ --fresh --no-update-check --no-welcome --gpu-particle-selftest 2 --bench-out "$RUNNER_TEMP/gpuparticles.json"
    test -s "$RUNNER_TEMP/gpuparticles.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-gpudiag" build/NyrexVJ --fresh --no-update-check --no-welcome --gpu-diag-selftest --bench-out "$RUNNER_TEMP/gpudiag.json"
    test -s "$RUNNER_TEMP/gpudiag.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-stress" build/NyrexVJ --fresh --no-update-check --no-welcome --stress 40 --bench-out "$RUNNER_TEMP/stress.json"
    test -s "$RUNNER_TEMP/stress.json"
    return 0
}

run_part2() {
    if [ -n "${FFMPEG_SDK:-}" ]; then
      NYREXVJ_REQUIRE_VIDEO=1 python3 -B scripts/test_stream_input.py --binary build/NyrexVJ --ffmpeg "$FFMPEG_SDK/bin/ffmpeg" --out "$RUNNER_TEMP/stream.json"
      test -s "$RUNNER_TEMP/stream.json"
      python3 -B scripts/test_stream_output.py --binary build/NyrexVJ --ffmpeg "$FFMPEG_SDK/bin/ffmpeg" --out "$RUNNER_TEMP/stream-out.json"
      test -s "$RUNNER_TEMP/stream-out.json"
    fi
    if [ -n "${FFMPEG_SDK:-}" ]; then
      NYREXVJ_REQUIRE_VIDEO=1 NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-record" build/NyrexVJ --fresh --no-update-check --no-welcome --record-selftest
      NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-offline" build/NyrexVJ --fresh --no-update-check --no-welcome --offline-selftest --bench-out "$RUNNER_TEMP/offline.json"
      test -s "$RUNNER_TEMP/offline.json"
    fi
    return 0
}

run_part3() {
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-shaderedit" build/NyrexVJ --fresh --no-update-check --no-welcome --shader-editor-selftest 30 --bench-out "$RUNNER_TEMP/shaderedit.json"
    test -s "$RUNNER_TEMP/shaderedit.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-shaderedit-ui" build/NyrexVJ --fresh --no-update-check --no-welcome --audio-demo --frames 100000 --shader-editor-uitest --bench-out "$RUNNER_TEMP/shaderedit-ui.json"
    test -s "$RUNNER_TEMP/shaderedit-ui.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-interface-ui" build/NyrexVJ --fresh --no-update-check --no-welcome --audio-demo --frames 100000 --interface-uitest --bench-out "$RUNNER_TEMP/interface-ui.json"
    test -s "$RUNNER_TEMP/interface-ui.json"
    python3 scripts/test_interface_recovery.py build/NyrexVJ --output "$RUNNER_TEMP/interface-recovery.json"
    test -s "$RUNNER_TEMP/interface-recovery.json"
    python3 scripts/test_library_kind.py build/NyrexVJ --with-window --output "$RUNNER_TEMP/library-kind.json"
    test -s "$RUNNER_TEMP/library-kind.json"
    return 0
}

run_part4() {
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-routing" build/NyrexVJ --fresh --no-update-check --no-welcome --routing-selftest 30 --bench-out "$RUNNER_TEMP/routing.json"
    test -s "$RUNNER_TEMP/routing.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-netsync" build/NyrexVJ --fresh --no-update-check --no-welcome --netsync-selftest --bench-out "$RUNNER_TEMP/netsync.json"
    test -s "$RUNNER_TEMP/netsync.json"
    for round in 1 2 3 4; do
        python3 scripts/test_netsync_two_instances.py build/NyrexVJ --output "$RUNNER_TEMP/netsync-two.json"
    done
    test -s "$RUNNER_TEMP/netsync-two.json"
    NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-failover" build/NyrexVJ --fresh --no-update-check --no-welcome --failover-selftest --bench-out "$RUNNER_TEMP/failover.json"
    test -s "$RUNNER_TEMP/failover.json"
    python3 scripts/test_failover_two_instances.py build/NyrexVJ --output "$RUNNER_TEMP/failover-two.json"
    test -s "$RUNNER_TEMP/failover-two.json"
    python3 scripts/check_unreal_plugin.py
    python3 scripts/test_check_unreal_plugin.py
    python3 scripts/test_package_unreal_plugin.py
    python3 scripts/test_unreal_link.py build/NyrexVJ --output "$RUNNER_TEMP/unreal-link.json"
    test -s "$RUNNER_TEMP/unreal-link.json"
    build/NyrexVJ --scene-selftest tests/data/models
    python3 scripts/test_shared_world.py build/NyrexVJ build/nvj_world_tests
    python3 scripts/test_event_automation.py build/NyrexVJ --output "$RUNNER_TEMP/event-automation.json"
    test -s "$RUNNER_TEMP/event-automation.json"
    python3 scripts/test_pixel_mapping.py build/NyrexVJ --output "$RUNNER_TEMP/pixel-mapping.json"
    test -s "$RUNNER_TEMP/pixel-mapping.json"
    if [ -n "${FFMPEG_SDK:-}" ]; then
      NYREXVJ_DATA_DIR="$RUNNER_TEMP/nyrexvj-video" build/NyrexVJ --fresh --no-update-check --no-welcome --video-selftest tests/data
    fi
    bash scripts/test_restart.sh build/NyrexVJ
    build/NyrexVJ --bench-nodes 5
    return 0
}

case "$part" in
  1) run_part1 ;;
  2) run_part2 ;;
  3) run_part3 ;;
  4) run_part4 ;;
  all) run_part1; run_part2; run_part3; run_part4 ;;
  *) echo "Unknown part $part, use 1, 2, 3, 4 or all" >&2; exit 2 ;;
esac

if [ "${#failed[@]}" -gt 0 ]; then
    printf '%s\n' "${#failed[@]} self tests failed:"
    printf '  %s\n' "${failed[@]}"
    if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
        printf '%s\n' "### Self tests, part $part: ${#failed[@]} failed" "" >> "$GITHUB_STEP_SUMMARY"
        printf -- '- `%s`\n' "${failed[@]}" >> "$GITHUB_STEP_SUMMARY"
    fi
    exit 1
fi
echo "All self tests of part $part passed"
