// Exercise the exported callbacks with a fake SDK host and a real, headless ImGui context.
#include "plugin.cpp"
#include <cstdio>
#include <cstdlib>
#include <string_view>
#define CHECK(expr)                                                                                               \
    do {                                                                                                          \
        if (!(expr)) {                                                                                            \
            std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expr);                                        \
            std::exit(1);                                                                                         \
        }                                                                                                         \
    } while (false)

void rules() {
    Game g(11);
    auto original = g.piece;
    g.cycle();
    CHECK(g.piece[2] == original[0]);
    g.cycle();
    g.cycle();
    CHECK(g.piece == original);
    for (int i = 0; i < width; ++i)
        g.move(-1);
    CHECK(g.x == 0);
    g.board[2][1] = 4;
    g.move(1);
    CHECK(g.x == 0);
    g.paused = true;
    g.tick(3);
    g.drop();
    g.cycle();
    CHECK(g.y == 0 && g.piece == original && g.board[height - 1][0] == 0);
    g.paused = false;
    g.tick(g.interval());
    CHECK(g.y == 1);

    g.restart();
    g.board[13] = {1, 1, 1, 1, 0, 0, 0};
    g.board[12][1] = g.board[11][1] = 1;
    CHECK(g.clear_wave() == 6);
    CHECK(g.board == Board{});
    for (int i = 0; i < 3; ++i)
        g.board[11 + i][i] = g.board[11 + i][6 - i] = 2;
    CHECK(g.clear_wave() == 6);
    g.board[13] = {2, 2, 0, 0, 0, 0, 0};
    g.x = 2;
    g.piece = {4, 3, 1};
    g.board[13][2] = 2;
    g.board[13][3] = g.board[13][4] = 1;
    CHECK(g.landing() == 10);
    auto next = g.next;
    g.drop();
    CHECK(g.score == 90 && g.chain == 2 && g.cleared == 6);
    CHECK(g.board[13][2] == 3 && g.board[12][2] == 4 && g.piece == next);
    g.board = {};
    for (int r = 3; r < height; ++r)
        g.board[r][width / 2] = 4 + r % 2;
    g.piece = {1, 3, 2};
    g.drop();
    CHECK(g.over);
    g.restart();
    CHECK(g.playing() && g.score == 0 && g.best == 90 && g.board == Board{});
    const double speed = g.interval();
    g.cleared = 30;
    CHECK(g.level() == 2 && g.interval() < speed);
}

HailstoneCommandFn command{}, alias{};
bool legacyClient{};
std::string_view menu;
HailstoneUiFn showFn{}, drawFn{}, closeFn{};
double testScale{};
void callbacks() {
    ImGui::CreateContext();
    auto &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1024, 768};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    PluginHostApi api{};
    api.size = sizeof(api);
    api.abi = HAILSTONE_PLUGIN_ABI;
    api.add_command = [](void *, const char *name, HailstoneCommandFn fn, void *) {
        if (std::string_view(name) == "/gems") {
            if (legacyClient) return 0;
            command = fn;
        } else {
            CHECK(std::string_view(name) == "/gemfall");
            alias = fn;
        }
        return 1;
    };
    api.remove_command = [](void *, const char *name) {
        if (std::string_view(name) == "/gems") {
            CHECK(command);
            command = nullptr;
        } else {
            CHECK(std::string_view(name) == "/gemfall" && alias);
            alias = nullptr;
        }
    };
    api.add_menu = [](void *, const char *, const char *line) {
        menu = line;
        return 1;
    };
    api.imgui_context = [](void *) -> void * { return ImGui::GetCurrentContext(); };
    api.add_ui_function = [](void *, const char *name, HailstoneUiFn fn, void *) {
        std::string_view key(name);
        if (key == "shown") showFn = fn;
        if (key == "drawBoard") drawFn = fn;
        if (key == "closeBoard") closeFn = fn;
        return 1;
    };
    api.out_value = [](void *, HailstoneOut *, const HailstoneValue *v) {
        CHECK(v->kind == HAILSTONE_BOOL && v->i);
    };
    api.arg = [](void *, const HailstoneArgs *, size_t index, HailstoneValue *v) {
        CHECK(index == 0);
        *v = {HAILSTONE_FLOAT, 0, testScale, nullptr};
        return 1;
    };
    hailstone_plugin_set_host(&api);
    InitializePlugin();
    CHECK(command && command == alias && menu == "/gems");
    command(nullptr, "");
    auto frame = [] {
        ImGui::NewFrame();
        OnUpdateImGui();
        ImGui::Render();
    };
    frame();
    frame();
    CHECK(visible && game.playing() && ImGui::GetDrawData()->TotalVtxCount > 0);
    io.AddKeyEvent(ImGuiKey_LeftArrow, true);
    frame();
    CHECK(game.x == width / 2 - 1);
    io.AddKeyEvent(ImGuiKey_LeftArrow, false);
    OnBeginZone();
    frame();
    CHECK(game.paused);
    command(nullptr, "");
    CHECK(!visible);
    CHECK(showFn && drawFn && closeFn);
    CHECK(!showFn(nullptr, nullptr, nullptr));
    command(nullptr, "");
    io.DisplaySize = {1920, 1080};
    for (double scale : {0.6, 1., 2.}) {
        testScale = scale;
        const auto s = static_cast<float>(scale);
        ImGui::NewFrame();
        CHECK(showFn(nullptr, nullptr, nullptr));
        ImGui::SetNextWindowSize({324 * s, 420 * s});
        ImGui::Begin("Modern");
        ImGui::PushFont(nullptr, 16 * s);
        drawFn(nullptr, nullptr, nullptr);
        CHECK(boardFrame == ImGui::GetFrameCount());
        CHECK(ImGui::GetContentRegionAvail().y >= -1);
        ImGui::PopFont();
        ImGui::End();
        OnUpdateImGui();
        ImGui::Render();
        CHECK(ImGui::GetIO().MetricsRenderWindows == 1);
    }
    game.paused = false;
    ImGui::NewFrame();
    CHECK(showFn(nullptr, nullptr, nullptr));
    OnUpdateImGui();
    ImGui::Render();
    CHECK(game.paused && io.MetricsRenderWindows == 0);
    closeFn(nullptr, nullptr, nullptr);
    CHECK(!visible);
    ShutdownPlugin();
    CHECK(!command && !alias);
    legacyClient = true;
    InitializePlugin();
    CHECK(!command && alias && menu == "/gemfall");
    alias(nullptr, "");
    CHECK(visible);
    ShutdownPlugin();
    CHECK(!visible && !alias);
    ImGui::DestroyContext();
}

int main() {
    CHECK(hailstone_plugin_imgui_compatible(IMGUI_VERSION_NUM, sizeof(ImGuiIO), sizeof(ImGuiStyle),
                                           sizeof(ImDrawVert), sizeof(ImDrawIdx), sizeof(ImWchar)));
    CHECK(!hailstone_plugin_imgui_compatible(IMGUI_VERSION_NUM, sizeof(ImGuiIO) + 1, sizeof(ImGuiStyle),
                                            sizeof(ImDrawVert), sizeof(ImDrawIdx), sizeof(ImWchar)));
    rules();
    callbacks();
}
