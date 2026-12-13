#include "game.h"
#include "hailstone_plugin.h"
#include <chrono>
#include <cstdio>
#include <imgui.h>
#include <string_view>

static_assert(IMGUI_VERSION_NUM == 19300, "Use Hailstone ABI 4's Dear ImGui 1.93.0");
HAILSTONE_PLUGIN

namespace {
using namespace gemfall;
Game game(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
bool visible{}, registered{}, opening{};
double lastFrame{};
int modernFrame = -1, boardFrame = -1;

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
        draw.AddNgon(p, radius, ImGui::GetColorU32(colors[kind], 0.42f), sides[kind],
                     std::max(1.0f, size * 0.055f));
        return;
    }
    draw.AddNgonFilled(p, radius, ImGui::GetColorU32(colors[kind]), sides[kind]);
    draw.AddNgonFilled({p.x, p.y + radius * 0.12f}, radius * 0.7f, ImGui::GetColorU32(IM_COL32(22, 9, 50, 70)),
                       sides[kind]);
    draw.AddNgonFilled({p.x - radius * 0.16f, p.y - radius * 0.2f}, radius * 0.48f,
                       ImGui::GetColorU32(IM_COL32(255, 255, 255, 90)), sides[kind]);
    draw.AddCircleFilled({p.x - radius * 0.22f, p.y - radius * 0.27f}, radius * 0.14f,
                         ImGui::GetColorU32(IM_COL32_WHITE));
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
            draw.AddRectFilled({p.x - inset, p.y - inset}, {p.x + inset, p.y + inset},
                               c == game.x && game.playing() ? ImGui::GetColorU32(ImGuiCol_HeaderHovered)
                                                             : ImGui::GetColorU32(ImGuiCol_FrameBg),
                               size * 0.1f);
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
                           ImGui::GetColorU32(ImGuiCol_TitleBgActive));
        draw.AddText({mid.x - extent.x / 2, mid.y - extent.y / 2}, ImGui::GetColorU32(ImGuiCol_Text), label);
    }
}

void panel(float size, float w, float scale, float room) {
    auto stat = [w](const char *label, int value) {
        char text[24];
        std::snprintf(text, sizeof text, "%d", value);
        const float right = ImGui::GetCursorPosX() + w;
        ImGui::TextDisabled("%s", label);
        ImGui::SameLine();
        ImGui::SetCursorPosX(right - ImGui::CalcTextSize(text).x);
        ImGui::TextUnformatted(text);
    };
    stat("Score", game.score);
    stat("Best", game.best);
    stat("Level", game.level());
    stat("Chain", game.chain);
    // Keep the pause menu in view when Modern clamps the window to the display.
    const float controls = 5 * ImGui::GetFrameHeightWithSpacing();
    const float line = ImGui::GetTextLineHeightWithSpacing();
    const float space = room - 4 * line - controls;
    if (space >= 24 * scale) {
        const bool compact = space < 64 * scale + line;
        if (!compact) ImGui::TextDisabled("Next");
        auto p = ImGui::GetCursorScreenPos();
        const float preview = std::min({size, 32 * scale, (space - (compact ? 0 : line)) / 3});
        ImGui::Dummy({w, 3 * preview});
        auto &draw = *ImGui::GetWindowDrawList();
        draw.AddRectFilled(p, {p.x + w, p.y + 3 * preview}, ImGui::GetColorU32(ImGuiCol_FrameBg), 5 * scale);
        for (int i = 0; i < 3; ++i)
            jewel(draw, {p.x + w / 2, p.y + (static_cast<float>(i) + 0.5f) * preview}, preview, game.next[i]);
    }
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

bool context() {
    auto *ctx = static_cast<ImGuiContext *>(host->imgui_context(host->host));
    if (!ctx) return false;
    ImGui::SetCurrentContext(ctx);
    return true;
}

void contents(float scale, bool modern) {
    const double now = ImGui::GetTime();
    const double dt = lastFrame ? now - lastFrame : 0;
    lastFrame = now;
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

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6 * scale, 5 * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4 * scale, 4 * scale));
    const float side = 126 * scale;
    const float gap = 12 * scale;
    const auto area = ImGui::GetContentRegionAvail();
    const float size = modern
                           ? std::max(1.f, std::min((area.x - side - gap) / width,
                                                    (area.y - ImGui::GetTextLineHeight() - 12 * scale) / height))
                           : 30 * scale;
    if (modern)
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, (area.x - side - gap - width * size) / 2));
    board(size);
    ImGui::SameLine(0, gap);
    ImGui::BeginGroup();
    panel(size, side, scale, modern ? area.y - ImGui::GetTextLineHeightWithSpacing() - 6 * scale : size * height);
    ImGui::EndGroup();
    if (!modern || ImGui::GetContentRegionAvail().y >= ImGui::GetTextLineHeight())
        ImGui::TextDisabled("Match 3 or more in any direction.");
    ImGui::PopStyleVar(2);
    if (game.playing() && HAILSTONE_HOST_HAS(host, request_ui_refresh))
        host->request_ui_refresh(host->host,
                                 static_cast<uint32_t>(1000 * std::max(0.0, game.interval() - game.elapsed)));
}

// The pack draws before OnUpdateImGui. Claim the frame even when rolled up.
int shown(void *, const HailstoneArgs *, HailstoneOut *out) {
    if (!visible || !context()) return 0;
    modernFrame = ImGui::GetFrameCount();
    HailstoneValue value{HAILSTONE_BOOL, 1, 0, nullptr};
    host->out_value(host->host, out, &value);
    return 1;
}
int drawBoard(void *, const HailstoneArgs *args, HailstoneOut *) {
    if (!visible || !context() || modernFrame != ImGui::GetFrameCount() || boardFrame == modernFrame) return 0;
    HailstoneValue v{};
    if (!host->arg(host->host, args, 0, &v)) return 0;
    const auto scale = static_cast<float>(v.kind == HAILSTONE_INT ? static_cast<double>(v.i) : v.f);
    if (!(scale > 0 && scale <= 32)) return 0;
    boardFrame = modernFrame;
    if (opening) ImGui::SetWindowFocus();
    opening = false;
    contents(scale, true);
    return 0;
}
int closeBoard(void *, const HailstoneArgs *, HailstoneOut *) {
    visible = false;
    return 0;
}
} // namespace

HAILSTONE_API void InitializePlugin() {
    if (HAILSTONE_HOST_HAS(host, add_ui_function)) {
        host->add_ui_function(host->host, "shown", shown, nullptr);
        host->add_ui_function(host->host, "drawBoard", drawBoard, nullptr);
        host->add_ui_function(host->host, "closeBoard", closeBoard, nullptr);
    }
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

    if (!context()) return;
    if (modernFrame == ImGui::GetFrameCount()) {
        if (boardFrame != modernFrame) game.paused = true;
        return;
    }
    if (opening) ImGui::SetNextWindowFocus();
    opening = false;
    if (ImGui::Begin("Gemfall###hailstone_gemfall", &visible,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNavInputs)) {
        contents(ImGui::GetFontSize() / 16, false);
    } else
        game.paused = true;
    ImGui::End();
}
