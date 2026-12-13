#include "game.h"
#include "hailstone_plugin.h"
#include <chrono>
#include <imgui.h>
#include <string_view>

static_assert(IMGUI_VERSION_NUM == 19300, "Use Hailstone ABI 4's Dear ImGui 1.93.0");
HAILSTONE_PLUGIN

namespace {
using namespace gemfall;
Game game(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
bool visible{}, registered{}, opening{};
double lastFrame{};

void toggle(void *, const char *) {
    visible = !visible;
    opening = visible;
    lastFrame = 0;
}

// Hailstone reserves /gems in the stock table. Only redirect the standalone command.
const char *rewrite(const char *line) {
    if (!registered || !line) return nullptr;
    std::string_view word(line);
    const auto start = word.find_first_not_of(" \t");
    if (start == word.npos) return nullptr;
    word = word.substr(start, word.find_last_not_of(" \t") - start + 1);
    if (word.size() != 5 || word.front() != '/') return nullptr;
    for (size_t i = 1; i < 5; ++i)
        if (word[i] != "/gems"[i] && word[i] != "/GEMS"[i]) return nullptr;
    return "/gemfall";
}

void jewel(ImDrawList &draw, ImVec2 p, float size, int kind, bool ghost = false) {
    constexpr ImU32 colors[] = {0,
                                IM_COL32(255, 98, 118, 255),
                                IM_COL32(60, 224, 183, 255),
                                IM_COL32(255, 197, 75, 255),
                                IM_COL32(95, 175, 255, 255),
                                IM_COL32(193, 135, 255, 255)};
    constexpr int sides[] = {0, 4, 6, 3, 16, 5};
    const float radius = size * 0.43f;
    if (ghost) {
        draw.AddNgon(p, radius, colors[kind] & 0x67ffffffu, sides[kind], 1.5f);
        return;
    }
    draw.AddNgonFilled(p, radius, colors[kind], sides[kind]);
    draw.AddNgonFilled({p.x, p.y + radius * 0.12f}, radius * 0.7f, IM_COL32(22, 9, 50, 70), sides[kind]);
    draw.AddNgonFilled({p.x - radius * 0.16f, p.y - radius * 0.2f}, radius * 0.48f, IM_COL32(255, 255, 255, 90),
                       sides[kind]);
    draw.AddCircleFilled({p.x - radius * 0.22f, p.y - radius * 0.27f}, radius * 0.14f, IM_COL32_WHITE);
}

void board(float size) {
    auto &draw = *ImGui::GetWindowDrawList();
    const auto origin = ImGui::GetCursorScreenPos();
    ImGui::Dummy({width * size, height * size});
    auto center = [&](int x, int y) {
        return ImVec2(origin.x + (static_cast<float>(x) + 0.5f) * size,
                      origin.y + (static_cast<float>(y) + 0.5f) * size);
    };
    for (int r = 0; r < height; ++r)
        for (int c = 0; c < width; ++c) {
            const auto p = center(c, r);
            const float inset = size * 0.48f;
            draw.AddRectFilled(
                {p.x - inset, p.y - inset}, {p.x + inset, p.y + inset},
                c == game.x && game.playing() ? IM_COL32(36, 50, 78, 255) : IM_COL32(16, 22, 39, 255), 3);
            if (game.board[r][c]) jewel(draw, p, size, game.board[r][c]);
        }
    if (!game.over) {
        const int end = game.landing();
        for (int i = 0; i < 3; ++i) {
            if (end + i > game.y + 2) jewel(draw, center(game.x, end + i), size, game.piece[i], true);
            jewel(draw, center(game.x, game.y + i), size, game.piece[i]);
        }
    }
    if (!game.playing()) {
        const char *label = game.over ? "GAME OVER" : "PAUSED";
        const auto mid = center(width / 2, height / 2);
        auto extent = ImGui::CalcTextSize(label);
        draw.AddRectFilled({origin.x, mid.y - size}, {origin.x + width * size, mid.y + size},
                           IM_COL32(9, 12, 26, 235));
        draw.AddText({mid.x - extent.x / 2, mid.y - extent.y / 2}, IM_COL32_WHITE, label);
    }
}

void panel(float size) {
    const float w = size * 4.6f;
    ImGui::TextColored({0.45f, 0.9f, 0.85f, 1}, "GEMFALL");
    ImGui::Text("Score  %d\nBest   %d\nLevel  %d\nChain  x%d", game.score, game.best, game.level(), game.chain);
    ImGui::Spacing();
    ImGui::TextDisabled("NEXT");
    auto p = ImGui::GetCursorScreenPos();
    ImGui::Dummy({w, 3 * size});
    for (int i = 0; i < 3; ++i)
        jewel(*ImGui::GetWindowDrawList(), {p.x + w / 2, p.y + (static_cast<float>(i) + 0.5f) * size}, size,
              game.next[i]);

    ImGui::BeginDisabled(!game.playing());
    if (ImGui::Button("Left", {w / 2 - ImGui::GetStyle().ItemSpacing.x / 2, 0})) game.move(-1);
    ImGui::SameLine();
    if (ImGui::Button("Right", {w / 2 - ImGui::GetStyle().ItemSpacing.x / 2, 0})) game.move(1);
    if (ImGui::Button("Cycle  [Up]", {w, 0})) game.cycle();
    if (ImGui::Button("Drop  [Down]", {w, 0})) game.drop();
    ImGui::EndDisabled();
    if (game.over) {
        if (ImGui::Button("Play again", {w, 0})) game.restart();
    } else {
        if (ImGui::Button(game.paused ? "Resume  [P]" : "Pause  [P]", {w, 0})) game.paused = !game.paused;
        if (game.paused && ImGui::Button("New game", {w, 0})) game.restart();
    }
}
} // namespace

HAILSTONE_API void InitializePlugin() {
    registered = AddCommand("/gemfall", toggle, nullptr) != 0;
    if (registered && HAILSTONE_HOST_HAS(host, add_menu)) host->add_menu(host->host, "Gemfall", "/gemfall");
}
HAILSTONE_API const HailstoneHooks *hailstone_plugin_hooks() {
    static const HailstoneHooks hooks = [] {
        HailstoneHooks table{};
        table.size = sizeof(table);
        table.command_line = rewrite;
        return table;
    }();
    return &hooks;
}
HAILSTONE_API void ShutdownPlugin() {
    if (registered) RemoveCommand("/gemfall");
    visible = registered = false;
}
HAILSTONE_API void OnBeginZone() {
    if (visible) game.paused = true;
}
HAILSTONE_API void OnUpdateImGui() {
    if (!visible) return;
    auto *ctx = static_cast<ImGuiContext *>(host->imgui_context(host->host));
    if (!ctx) return;
    ImGui::SetCurrentContext(ctx);
    const double now = ImGui::GetTime();
    const double dt = lastFrame ? now - lastFrame : 0;
    lastFrame = now;
    if (opening) ImGui::SetNextWindowFocus();
    opening = false;
    if (ImGui::Begin("Gemfall###hailstone_gemfall", &visible,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNavInputs)) {
        if (!ImGui::IsWindowFocused() || ImGui::GetIO().WantTextInput || dt > 1.5)
            game.paused = true;
        else if (!game.over) {
            if (ImGui::IsKeyPressed(ImGuiKey_P, false)) game.paused = !game.paused;
            if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) game.move(-1);
            if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) game.move(1);
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, false)) game.cycle();
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, false)) game.drop();
            game.tick(std::clamp(dt, 0.0, 1.0));
        }
        const float size = ImGui::GetFontSize() * 1.65f;
        board(size);
        ImGui::SameLine();
        ImGui::BeginGroup();
        panel(size);
        ImGui::EndGroup();
        ImGui::TextDisabled("Line up 3 or more in any direction.");
        if (game.playing() && HAILSTONE_HOST_HAS(host, request_ui_refresh))
            host->request_ui_refresh(host->host,
                                     static_cast<uint32_t>(1000 * std::max(0.0, game.interval() - game.elapsed)));
    } else
        game.paused = true;
    ImGui::End();
}
