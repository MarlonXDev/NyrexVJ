"use strict";

const childProcess = require("child_process");
const fs = require("fs");
const os = require("os");
const path = require("path");

const paths = process.argv.slice(2);
if (paths.length !== 3) {
    console.error("usage: node sim_selftest.js <simulator> <bridge script> <tests/mixxx folder>");
    process.exit(2);
}
const simulator = paths[0];
const bridge = paths[1];
const folder = paths[2];
const probes = path.join(folder, "probes");
const scenarios = path.join(folder, "scenarios");

let failures = 0;
let checks = 0;

function expect(name, condition, detail) {
    checks++;
    if (condition) {
        console.log("ok    " + name);
    } else {
        failures++;
        console.log("FAIL  " + name + (detail ? ": " + detail : ""));
    }
}

function run(args) {
    const result = childProcess.spawnSync(process.execPath, [simulator].concat(args), { encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
    return { status: result.status, out: result.stdout || "", err: result.stderr || "" };
}

function probe(name, extra) {
    return run([path.join(probes, name), "--scenario", path.join(probes, "probe.json")].concat(extra || []));
}

const rejected = [
    ["reads_title.js", "[Channel1],title"],
    ["reads_bar_phase.js", "[Channel1],bar_distance"],
    ["connects_unknown.js", "engine.makeConnection on [Channel1],artist"],
    ["reads_missing_deck.js", "only 2 decks exist"],
    ["swallows_violation.js", "[Channel1],title"],
    ["sets_value.js", "engine.setValue"],
    ["sends_sysex.js", "sendSysexMsg"],
    ["sends_wide_byte.js", "not a valid MIDI short message"]
];
for (const entry of rejected) {
    const result = probe(entry[0]);
    expect(entry[0] + " is rejected with exit code 3", result.status === 3, "exit " + result.status + " " + result.err.trim());
    expect(entry[0] + " names the reason", result.err.indexOf(entry[1]) >= 0, result.err.trim());
    expect(entry[0] + " writes no session", result.out === "");
}

const allowed = probe("reads_allowed.js");
expect("reads_allowed.js passes with the allowed controls", allowed.status === 0, allowed.err.trim());
const parsed = JSON.parse(allowed.out);
expect("a scenario session is marked as emulated", parsed.emulated === true && /not a Mixxx measurement/.test(parsed.note));
expect("a scenario session names its scenario and seed", parsed.scenario === "probe" && parsed.seed === 1);

const short = JSON.parse(probe("short_timer.js").out);
expect("a timer below 20 ms is raised to 20 ms and counted", short.timerIntervalsRaised === 1);

const plain = run([path.join(probes, "reads_allowed.js")]);
expect("the plain session without a scenario still runs", plain.status === 0 && JSON.parse(plain.out).messages.length === 2);

const jitter = path.join(scenarios, "jitter.json");
const first = run([bridge, "--scenario", jitter]);
const second = run([bridge, "--scenario", jitter]);
expect("the same seed gives the same session", first.status === 0 && first.out === second.out && first.out.length > 1000);
const other = run([bridge, "--scenario", jitter, "--seed", "99"]);
expect("another seed gives another session", other.status === 0 && other.out !== first.out);
const same = run([bridge, "--scenario", jitter, "--seed", "7"]);
expect("the seed of the file and --seed 7 agree", same.out === first.out);

const loss = JSON.parse(run([bridge, "--scenario", path.join(scenarios, "message_loss.json")]).out);
expect("message loss drops messages and keeps the order", loss.dropped > 0 && loss.messages.length === loss.sent - loss.dropped
    && loss.messages.every(function (row, index) { return index === 0 || row[0] >= loss.messages[index - 1][0]; }));

const temporary = fs.mkdtempSync(path.join(os.tmpdir(), "mixxx-sim-"));
const bad = path.join(temporary, "bad.json");
fs.writeFileSync(bad, JSON.stringify({ name: "bad", decks: [{}], events: [{ at: 0, op: "fly" }] }));
const badRun = run([bridge, "--scenario", bad]);
expect("an unknown event op in a scenario is refused with exit code 2", badRun.status === 2 && /unknown event op/.test(badRun.err), "exit " + badRun.status + " " + badRun.err.trim());
fs.writeFileSync(bad, JSON.stringify({ name: "bad", decks: [{ colour: 1 }], events: [] }));
const fieldRun = run([bridge, "--scenario", bad]);
expect("an unknown deck field is refused with exit code 2", fieldRun.status === 2 && /unknown deck field/.test(fieldRun.err));
fs.rmSync(temporary, { recursive: true, force: true });

const real = run([bridge, "--scenario", path.join(scenarios, "four_decks.json")]);
expect("the real bridge script runs four decks inside the allowed controls", real.status === 0, real.err.trim());

console.log(checks - failures + " of " + checks + " checks passed (emulator self test, not a Mixxx test)");
process.exit(failures === 0 ? 0 : 1);
