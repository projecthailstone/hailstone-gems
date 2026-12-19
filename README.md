# Gemfall for Hailstone

Gemfall is a falling-gem puzzle for Hailstone 0.7.3-beta or later.

## Install and play

On Hailstone’s login screen open **Add-ons** and choose **gems**, or paste `https://github.com/projecthailstone/hailstone-gems`. In game, type `/plugin gems load` if the plugin is not already loaded.

Open or hide the board with **`/gemfall`** or the **Gemfall** menu entry. **`/gems`** also works on clients that have removed the old command stub.

Move each vertical trio with Left and Right. Up cycles its order. Down drops it onto the outlined cells. Use P to pause or resume, or play entirely with the buttons. Pause to start a new game. Zoning or losing window focus pauses play. Closing the window keeps your board until the plugin unloads.

Match three or more identical shapes horizontally, vertically or diagonally. Each cleared gem earns 10 points, counted once even at an intersection. Gravity can trigger another wave worth double, then triple, and so on. Every 30 clears of individual gems speeds up the fall. Keep the three center spawn cells free. The best score lives for this plugin session.

In Modern, right-click the dialog for Scale, Opacity, Fades and reset options. Ctrl+wheel zooms from 60% to 200%. Drag an edge or the corner to resize the board area. Modern remembers the layout per character. Rolling up the dialog pauses play. Other packs use the standalone window.

## Build and install locally

Start with a built Hailstone checkout beside the hailstone-addons folder. The build uses its public SDK and the same Dear ImGui 1.93.0 sources. Use the 0.7.8-beta SDK or newer to export the layout check for the shared ImGui context. Override CLIENT or IMGUI with CMake cache paths for a different layout.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix ../../hailstone-client/build/hailstone
```

The install places the library and dependency notices under `plugins/gems/`. Restart Hailstone if it was running. Servers control plugin permissions. The plugin registers both commands directly and uses only `commands` and `ui`. On older clients that reserve `/gems`, use `/gemfall` or the menu. No game files or server changes are needed.

## Package a Linux x64 build

```sh
cmake --install build --prefix build/stage
../../hailstone-client/tools/make_addon.py --name gems --kind plugin --version 0.3.1 \
  --caps commands,ui --required-tlos none --suggested-tlos none \
  --description "Gemfall, a falling-gem puzzle. Open with /gems or /gemfall." \
  --platform linux-x64=build/stage/plugins/gems --out release
../../hailstone-client/build/hailstone_sign sign .keys/gems.key release/hailstone-addon.txt
```

Keep the original private signing key offline and backed up for future versions. Never distribute it with a release.
