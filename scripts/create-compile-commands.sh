cmake -S . -B build-ninja -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
sed -i '' 's|/build-ninja|/build|g' build-ninja/compile_commands.json
cp build-ninja/compile_commands.json . 
jq '[.[] | select(.file | test("JUCE|melatonin") | not)]' ./compile_commands.json > compile_commands_filtered.json
mv compile_commands_filtered.json ./build/compile_commands.json


# rm -rf build-ninja
