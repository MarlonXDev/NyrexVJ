"use strict";

const childProcess = require("child_process");
const fs = require("fs");
const path = require("path");

const simulator = path.join(__dirname, "mixxx_sim.js");
const rest = process.argv.slice(2);
const writing = rest.indexOf("--write") >= 0;
const paths = rest.filter(function (arg) { return arg !== "--write"; });
if (paths.length !== 3) {
    console.error("usage: node check_scenarios.js <bridge script> <scenario folder> <recording folder> [--write]");
    process.exit(2);
}
const script = paths[0];
const scenarioFolder = paths[1];
const recordingFolder = paths[2];

const names = fs.readdirSync(scenarioFolder).filter(function (file) { return /\.json$/.test(file); }).sort();
if (names.length === 0) {
    console.error("no scenario files in " + scenarioFolder);
    process.exit(2);
}

let failed = 0;
for (const file of names) {
    const name = file.replace(/\.json$/, "");
    const scenario = path.join(scenarioFolder, file);
    const recording = path.join(recordingFolder, "session_" + name + ".json");
    const arguments_ = writing
        ? [simulator, script, "--scenario", scenario, "--out", recording]
        : [simulator, script, "--scenario", scenario, "--check", recording];
    const run = childProcess.spawnSync(process.execPath, arguments_, { encoding: "utf8" });
    if (run.status === 0) {
        console.log((writing ? "WROTE " : "PASS  ") + name + " (emulated)");
    } else {
        failed++;
        console.log("FAIL  " + name + " (emulated): " + (run.stderr || run.stdout || "no output").trim());
    }
}
console.log(names.length - failed + " of " + names.length + " emulated scenarios " + (writing ? "written" : "match their recordings"));
process.exit(failed === 0 ? 0 : 1);
