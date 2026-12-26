#include "Editor/Panels/StatsPanel.h"

#include <algorithm>
#include <imgui.h>

void StatsPanel::draw() {
    const ImGuiIO& io = ImGui::GetIO();
    worstSoFar = std::max(worstSoFar, io.DeltaTime * 1000.0f);
    second += io.DeltaTime;
    if (second >= 1.0f) {
        worst = worstSoFar;
        worstSoFar = 0.0f;
        second = 0.0f;
    }

    ImGui::Text("%.0f fps, %.2f ms", io.Framerate, 1000.0f / io.Framerate);
    ImGui::Text("worst frame: %.2f ms", worst);
    ImGui::Text("detached windows: %d", ImGui::GetPlatformIO().Viewports.Size - 1);   // the first is the main window
}
