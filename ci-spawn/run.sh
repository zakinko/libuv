#!/bin/sh
# Build upstream and the fix, run the stack base check and the test suite.
set -u
sysctl kern.osrelease kern.osrevision
cp src/unix/process.c ci-spawn/process.c.fix
for v in base fix; do
  cp ci-spawn/process.c.$v src/unix/process.c
  cmake -S . -B build-$v -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug >/dev/null || exit 1
  cmake --build build-$v -j3 >/dev/null || exit 1
  cc -Iinclude -o build-$v/stackbase ci-spawn/stackbase.c build-$v/libuv.a -lpthread -lkvm || exit 1
done
for v in base fix; do
  echo "=== stackbase, $v"
  ./build-$v/stackbase; echo "  rc=$?"
done
for v in base fix; do
  echo "=== uv_run_tests_a, $v"
  (cd build-$v && ./uv_run_tests_a > ../tests-$v.log 2>&1; echo "rc=$?")
  echo "ok: $(grep '^ok ' tests-$v.log | grep -vc SKIP)  skip: $(grep -c '^ok .*# SKIP' tests-$v.log)"
  grep '^not ok' tests-$v.log | sed 's/^/  /'
done
