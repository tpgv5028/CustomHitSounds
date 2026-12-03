& cmake -G "Ninja" -DCMAKE_BUILD_TYPE="RelWithDebInfo" . -B build
if ($LastExitCode -ne 0) { exit $LastExitCode }
& cmake --build ./build
exit $LastExitCode
