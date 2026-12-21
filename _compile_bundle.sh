#!/usr/bin/env bash

cd ext/rusefi/firmware/
# Remove simulator build dependency and packaging lines from bundle.mk
sed -i 's|../simulator/build/rusefi_simulator.linux||g' bundle.mk
sed -i '/rusefi_simulator/d' bundle.mk

# Disable autoupdate_bundle in generated release.txt
sed -i 's/autoupdate_bundle=true/autoupdate_bundle=false/g' ../misc/actions/*.sh ../java_console/build.gradle 2>/dev/null || true

# Point hardcoded rusefi.com update checks in java_console to a non-routable local address so it fails silently
find ../java_console -name "*.java" -exec sed -i 's|https://rusefi.com|http://127.0.0.1:0|g' {} +

bash bin/compile.sh ../../../meta-info.env bundle
