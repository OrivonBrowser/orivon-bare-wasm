# c-ares 1.34.5 with its tests, which need GoogleTest: two CMake projects. Its tests run with
#   wasix-run c-ares/build/bin/arestest --gtest_filter=-*Live*
export ORIVON_BUILD=eh
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
fetch gtest https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.15.2 7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
fetch c-ares https://github.com/c-ares/c-ares/releases/download/v1.34.5/c-ares-1.34.5.tar.gz 7d935790e9af081c25c495fd13c2cfcda4792983418e96358ef6e7320ee06346
options=(-DCMAKE_TOOLCHAIN_FILE="$KIT/share/orivon.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$ORIVON_PREFIX" -DCMAKE_INSTALL_PREFIX="$ORIVON_PREFIX"
	# GoogleTest is C++ with exceptions, so this is the build without fork, and it compiles no test that needs one.
	-DCMAKE_CXX_FLAGS="--orivon-build=eh -DGTEST_HAS_FILE_SYSTEM=0")
cmake -S gtest -B gtest/build "${options[@]}" && cmake --build gtest/build -j "$JOBS" && cmake --install gtest/build
cmake -S c-ares -B c-ares/build "${options[@]}" -DCARES_STATIC=ON -DCARES_SHARED=OFF -DCARES_BUILD_TESTS=ON && cmake --build c-ares/build -j "$JOBS"
