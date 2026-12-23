import argparse
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

FIXTURES = pathlib.Path(__file__).resolve().parent
OPAL = FIXTURES.parent

WRONG_ARGUMENTS = ["scope-name", "scope-id", "run-id", "message-text", "message-id"]
TRACY = ["-Dopal::profiler=tracy"]
TRACY_CONSUMER = TRACY + ["-Dexpect-tracy=true"]
SHARED = {"package": ["-Dlibrary=true"], "opal": ["-Dopal::shared=true", "-Dopal-library=true"]}

CASES = {
    "profile": [
        ("consumer", "run", ["profile_consumer"], None),
        ("consumer, profiler=none", "run", ["-Dopal::profiler=none", "profile_consumer"], None),
        ("foreign Tracy define", "run", ["-Dforeign-tracy=true", "profile_consumer"], None),
        ("consumer, Tracy", "run", TRACY_CONSUMER + ["profile_consumer"], None),
    ]
    + [
        (f"wrong {name}{label}", "build", options + [f"-Dwrong-argument={name}", "profile_consumer"], r"second\.cpp.*error")
        for options, label in (([], ""), (TRACY_CONSUMER, ", Tracy"))
        for name in WRONG_ARGUMENTS
    ],
    "shared": [
        case
        for library in ("false", "true")
        for case in (
            (f"consumer, library={library}", "run", [f"-Dlibrary={library}", "shared_consumer"], None),
            (
                f"release consumer, library={library}",
                "build",
                [f"-Dlibrary={library}", "-Dmismatch=release", "shared_consumer"],
                r"opal_settings_release_unprofiled",
            ),
            (f"consumer, unused dropped, library={library}", "run", [f"-Dlibrary={library}", "-Ddrop-unused=true", "shared_consumer"], None),
            (
                f"release consumer, unused dropped, library={library}",
                "build",
                [f"-Dlibrary={library}", "-Ddrop-unused=true", "-Dmismatch=release", "shared_consumer"],
                r"opal_settings_release_unprofiled",
            ),
        )
    ]
    + [
        ("consumer, Tracy", "run", TRACY + ["shared_consumer"], None),
        ("unprofiled consumer, Tracy", "build", TRACY + ["-Dmismatch=unprofiled", "shared_consumer"], r"opal_settings_debug_unprofiled"),
    ]
    + [
        case
        for library in ("package", "opal")
        for case in (
            (f"consumer, Tracy, library={library}", "run", TRACY + SHARED[library] + ["shared_consumer"], None),
            (f"markers in two modules, library={library}", "run", TRACY + SHARED[library] + ["-Dplugin=true", "shared_consumer"], None),
            (
                f"unprofiled consumer, Tracy, library={library}",
                "build",
                TRACY + SHARED[library] + ["-Dmismatch=unprofiled", "shared_consumer"],
                r"opal_settings_debug_unprofiled",
            ),
        )
    ],
}


def stage(name, directory):
    shutil.copytree(FIXTURES / name, directory, dirs_exist_ok=True)
    for path in [directory / "builder.json", *directory.glob("*.rules.cpp")]:
        path.write_text(path.read_text(encoding="utf-8").replace("@opal_root@", OPAL.as_posix()), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description="Build the consumers in test-fixtures against this checkout of Opal.")
    parser.add_argument("fixture", choices=sorted(CASES))
    parser.add_argument("--dir", type=pathlib.Path, help="where the consumer is staged and built, outside the checkout")
    parser.add_argument("--verbose", action="store_true", help="print the output of every case")
    arguments, builder_arguments = parser.parse_known_args()

    directory = (arguments.dir or pathlib.Path(tempfile.gettempdir()) / f"opal-{arguments.fixture}-consumer").resolve()
    if directory == OPAL or OPAL in directory.parents:
        parser.error("--dir must be outside the Opal checkout, or builder takes the consumer for a part of Opal")
    stage(arguments.fixture, directory)

    failed = 0
    for name, command, options, expected_error in CASES[arguments.fixture]:
        run = subprocess.run(
            ["builder", command, f"--root={directory}", *builder_arguments, *options],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        if expected_error is None:
            passed = run.returncode == 0
        else:
            passed = run.returncode != 0 and re.search(expected_error, run.stdout) is not None
        failed += not passed
        print(f"{'passed' if passed else 'FAILED'}: {name}", flush=True)
        if arguments.verbose or not passed:
            print(run.stdout, flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
