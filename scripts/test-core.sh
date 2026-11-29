#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build-core
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/CoreTests.cpp -o build-core/island_core_tests
./build-core/island_core_tests
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/FeatureTests.cpp -o build-core/island_feature_tests
./build-core/island_feature_tests
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/MediaTests.cpp -o build-core/island_media_tests
./build-core/island_media_tests
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/NotificationTests.cpp -o build-core/island_notification_tests
./build-core/island_notification_tests
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/ActivityTests.cpp -o build-core/island_activity_tests
./build-core/island_activity_tests

"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/NavigationTests.cpp -o build-core/island_navigation_tests
./build-core/island_navigation_tests
