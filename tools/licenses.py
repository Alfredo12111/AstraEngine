"""Collect notices from verified sources, preserving upstream text and encoding."""
from pathlib import Path
import shutil

root = Path(__file__).resolve().parent.parent
dest = root/'licenses'
dest.mkdir(exist_ok=True)
sources = {
    "cgltf.txt": "cgltf-1.15/LICENSE",
    "GLFW.md": "glfw-3.4/LICENSE.md",
    "Dear-ImGui.txt": "imgui-1.91.9b/LICENSE.txt",
    "glslang-build.txt": "glslang-15.1.0/LICENSE.txt",
    "stb.txt": "stb-f0569113c93ad095470c54bf34a17b36646bbbb5/LICENSE",
    "Vulkan-Headers.md": "Vulkan-Headers-1.3.296/LICENSE.md",
    "Vulkan-Headers-Apache.txt": "Vulkan-Headers-1.3.296/LICENSES/Apache-2.0.txt",
    "Vulkan-Headers-MIT.txt": "Vulkan-Headers-1.3.296/LICENSES/MIT.txt",
    "VMA.txt": "VulkanMemoryAllocator-3.2.1/LICENSE.txt",
    "volk.md": "volk-vulkan-sdk-1.3.296.0/LICENSE.md",
    "json.txt": "json-license.txt",
    "JetBrains-Mono-OFL.txt": "OFL.txt"
}
for notice, source in sources.items():
    shutil.copyfile(root/'.deps'/source,dest/notice)
print(f'{len(sources)} notices staged.')
