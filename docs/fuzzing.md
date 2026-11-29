# Fuzzing

The targets in `fuzz/` are libFuzzer programs: libFuzzer feeds each one generated inputs, steered by the code they reach, and
keeps any input that crashes it. They build with builder only, with clang on Linux, the one toolchain that ships libFuzzer;
`-Dfuzzers=true` turns them on and does nothing on other platforms and compilers. CI runs each for a minute on every push, in
the `fuzz` job of `.github/workflows/builder.yml`.

| Target | Checks |
|--------|--------|
| `opal_fuzz_json_reader` | Any input parses or is refused with `InvalidArgument` and a position inside it. What parses can be written, read back and written again, and both writes give the same text. |

## Running one

```bash
mkdir -p /tmp/opal-fuzz/json /tmp/opal-fuzz/artifacts
builder run opal_fuzz_json_reader -Dfuzzers=true --toolchain=clang --config=RelWithDebInfo --sanitize=address,undefined -- \
  /tmp/opal-fuzz/json "$PWD/fuzz/corpus/json" -dict="$PWD/fuzz/json.dict" \
  -max_len=65536 -timeout=5 -rss_limit_mb=2048 -max_total_time=600 -artifact_prefix=/tmp/opal-fuzz/artifacts/
```

- The first directory is the working corpus: libFuzzer adds every input that reaches new code to it, and the next run starts
  from there. Keep it outside the repository. The second, `fuzz/corpus/<target>`, holds the seeds and is only read.
- Give the paths after `--` absolute, since the program does not run in the repository.
- `-timeout` reports an input that takes longer than that many seconds, which is how slow paths show up, and `-rss_limit_mb` one
  that makes the program use too much memory.
- `-jobs=N -workers=N` runs N fuzzers on the same corpus at once.
- Set `UBSAN_OPTIONS=halt_on_error=1`, or a UBSan finding is printed and fuzzing goes on.

A failure is written to `<artifact_prefix>crash-<hash>` (or `timeout-`, `oom-`). Run the target with that file as its only
argument to replay it, fix the cause, and add the file to `fuzz/corpus/<target>` so the seeds keep checking it.

`-Dfuzzers=true` builds into the same directory as the build without it (`out/linux-relwithdebinfo-asan-ubsan`), and turns on
coverage instrumentation for the library. Switching between the two rebuilds the library; pass `--build-dir` to keep them apart.

## Adding a target

1. Write `fuzz/<name>-fuzz.cpp` with `extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)`, declared before
   it is defined, since the build warns about a function with no earlier declaration. Check what the code promises with
   `OPAL_VERIFY`, which aborts, so libFuzzer keeps the input.
2. Give it a module and a target in `opal.rules.cpp`, as `OpalFuzzJsonReader` and `opal_fuzz_json_reader` are: the module adds
   `-fsanitize=fuzzer` to its compile and link flags, the target is enabled by `BuildsFuzzers(c)`.
3. Put seeds in `fuzz/corpus/<name>/`, small inputs that between them reach every feature, and a dictionary in `fuzz/<name>.dict`
   for tokens mutation would take long to find.
4. Add it to the `fuzz` job's matrix.

Seeds are exact bytes, so `.gitattributes` keeps checkout from converting their line endings.
