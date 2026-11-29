"""Materialize the Android submission fix without modifying the Plume checkout."""
from pathlib import Path
import sys


def prepare(source: str) -> str:
    replacements = [
        ("        const VkPipelineStageFlags waitStages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;",
         """        // The acquired image may first be used by a transfer or layout barrier.
        // VkSubmitInfo requires one destination stage mask per wait semaphore.
        thread_local std::vector<VkPipelineStageFlags> waitStages;
        waitStages.assign(waitSemaphoreVector.size(), VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);"""),
        ("            submitInfo.pWaitDstStageMask = &waitStages;",
         "            submitInfo.pWaitDstStageMask = waitStages.data();"),
    ]
    for old, new in replacements:
        if source.count(old) != 1:
            raise ValueError(f"Plume Vulkan submission contract changed: {old!r}")
        source = source.replace(old, new)
    return source


if __name__ == "__main__":
    source, output = map(Path, sys.argv[1:])
    content = prepare(source.read_text(encoding="utf-8"))
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != content:
        output.write_text(content, encoding="utf-8")
