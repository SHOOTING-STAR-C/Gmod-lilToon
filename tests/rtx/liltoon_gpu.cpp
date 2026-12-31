// SPDX-License-Identifier: MIT
#include <cassert>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <vector>
#include <vulkan/vulkan.h>
using std::ifstream;
using std::ios;
using std::vector;
#define VK(x)                                                                                                          \
    do                                                                                                                 \
    {                                                                                                                  \
        VkResult e = x;                                                                                                \
        if (e)                                                                                                         \
        {                                                                                                              \
            printf("Vulkan %d at %d\n", e, __LINE__);                                                                  \
            return 2;                                                                                                  \
        }                                                                                                              \
    } while (0)
struct V
{
    float x, y, z, w;
};
int main()
{
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_2;
    VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ic.pApplicationInfo = &app;
    VkInstance inst;
    VK(vkCreateInstance(&ic, nullptr, &inst));
    uint32_t count = 0;
    VK(vkEnumeratePhysicalDevices(inst, &count, nullptr));
    if (!count) return 2;
    vector<VkPhysicalDevice> devs(count);
    VK(vkEnumeratePhysicalDevices(inst, &count, devs.data()));
    auto gpu = devs[0];
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(gpu, &props);
    puts(props.deviceName);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, nullptr);
    vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, families.data());
    uint32_t qi = 0;
    while (qi < count && !(families[qi].queueFlags & VK_QUEUE_COMPUTE_BIT))
        qi++;
    if (qi == count) return 2;
    float priority = 1;
    VkDeviceQueueCreateInfo qc{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qc.queueFamilyIndex = qi;
    qc.queueCount = 1;
    qc.pQueuePriorities = &priority;
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dc.queueCreateInfoCount = 1;
    dc.pQueueCreateInfos = &qc;
    VkDevice device;
    VK(vkCreateDevice(gpu, &dc, nullptr, &device));
    VkQueue queue;
    vkGetDeviceQueue(device, qi, 0, &queue);
    VkPhysicalDeviceMemoryProperties mem;
    vkGetPhysicalDeviceMemoryProperties(gpu, &mem);
    auto allocation = [&](VkMemoryRequirements req, uint32_t flags) {
        uint32_t i = 0;
        while (i < mem.memoryTypeCount &&
               (!(req.memoryTypeBits & (1u << i)) || (mem.memoryTypes[i].propertyFlags & flags) != flags))
            i++;
        assert(i < mem.memoryTypeCount);
        return VkMemoryAllocateInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, req.size, i};
    };
    VkMemoryRequirements req;
    VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bc.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    bc.size = 32768;
    VkBuffer buf;
    VK(vkCreateBuffer(device, &bc, nullptr, &buf));
    vkGetBufferMemoryRequirements(device, buf, &req);
    auto a = allocation(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkDeviceMemory bm;
    VK(vkAllocateMemory(device, &a, nullptr, &bm));
    VK(vkBindBufferMemory(device, buf, bm, 0));
    void *cpu;
    VK(vkMapMemory(device, bm, 0, 32768, 0, &cpu));
    memset(cpu, 0, 32768);
    static_assert(sizeof(V) == 16);
    auto *rows = static_cast<V *>(cpu);
    // Test two view directions per material on a shared white texture.
    // Base, rim, emission, shadow, dual MatCap, second layer, alpha mask, outline.
    for (int j = 0; j < 8; j++)
    {
        auto *r = rows + 152 * j;
        r[0] = {1};
        r[1] = {0, 1};
        r[2] = {1, 1};
        r[3] = {1};
        r[64] = {1, 0, 0, 1};
        r[73] = {0, 1};
        r[112] = {0, 1};
        r[86] = {0, 0, 1};
        r[88] = {1};
        for (int i = 148; i < 152; i++)
            r[i] = {-1, -1, -1, -1};
        r[148].x = 0;
        if (j == 1)
        {
            r[64] = {0, 1, 0, 1};
            r[102] = {1};
            r[95] = {0, 0, 1, 1};
            r[96] = {0.5f, 0.01f, 1, 0};
        }
        if (j == 2)
        {
            r[33].z = 1;
            r[44] = {0, 0, 2, 1};
            r[47] = {1, 1, 0, 0};
        }
        if (j == 3)
        {
            r[65] = {0.25f, 0.25f, 0.25f, 1};
            r[67] = {0.65f, 0.1f, 0.25f, 0.1f};
            r[72].y = 1;
            r[118].z = 1;
            r[86].z = -1;
            r[87] = {1, 1, 1, 1};
        }
        if (j == 4)
        {
            r[10].z = 2;
            r[10].w = 4;
            r[148].z = 0;
            r[149].x = 0;
            r[70] = {1};
            r[71] = {0, 1};
            r[68] = {1, 0, 0, 1};
            r[91] = {0, 1, 0, 1};
            r[92] = {0, 0, 1, 1};
            r[93] = {1, 0, 0, 1};
        }
        if (j == 5)
        {
            r[33].x = 1;
            r[4].x = 11;
            r[150].w = 0;
            r[34] = {0, 1, 0, 0.5};
            r[37] = {0, 1, 0, 0};
        }
        if (j == 6)
        {
            r[10].x = 13;
            r[151].y = 0;
            r[75] = {1, 0.5, 0, 0};
        }
        if (j == 7)
        {
            r[11].w = 0.45f;
            r[12] = {0, 0, 0, 1};
        }
    }
    VkImageCreateInfo im{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    im.imageType = VK_IMAGE_TYPE_2D;
    im.format = VK_FORMAT_R8G8B8A8_UNORM;
    im.extent = {1, 1, 1};
    im.mipLevels = im.arrayLayers = 1;
    im.samples = VK_SAMPLE_COUNT_1_BIT;
    im.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VkImage image;
    VK(vkCreateImage(device, &im, nullptr, &image));
    vkGetImageMemoryRequirements(device, image, &req);
    a = allocation(req, 0);
    VkDeviceMemory memImage;
    VK(vkAllocateMemory(device, &a, nullptr, &memImage));
    VK(vkBindImageMemory(device, image, memImage, 0));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = image;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = im.format;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageView iv;
    VK(vkCreateImageView(device, &vi, nullptr, &iv));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    VkSampler sampler;
    VK(vkCreateSampler(device, &sci, nullptr, &sampler));
    VkDescriptorType types[] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER};
    VkDescriptorSetLayoutBinding b[4] = {};
    VkDescriptorPoolSize ps[4] = {};
    for (unsigned i = 0; i < 4; i++)
    {
        b[i] = {i, types[i], 1, VK_SHADER_STAGE_COMPUTE_BIT};
        ps[i] = {types[i], 1};
    }
    VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lc.bindingCount = 4;
    lc.pBindings = b;
    VkDescriptorSetLayout layout;
    VK(vkCreateDescriptorSetLayout(device, &lc, nullptr, &layout));
    VkDescriptorPoolCreateInfo pc{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pc.maxSets = 1;
    pc.poolSizeCount = 4;
    pc.pPoolSizes = ps;
    VkDescriptorPool pool;
    VK(vkCreateDescriptorPool(device, &pc, nullptr, &pool));
    VkDescriptorSetAllocateInfo si{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    si.descriptorPool = pool;
    si.descriptorSetCount = 1;
    si.pSetLayouts = &layout;
    VkDescriptorSet set;
    VK(vkAllocateDescriptorSets(device, &si, &set));
    VkDescriptorBufferInfo bi[2] = {{buf, 0, 24576}, {buf, 24576, 256}};
    VkDescriptorImageInfo ii{sampler, iv, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet writes[4] = {};
    for (unsigned i = 0; i < 4; i++)
        writes[i] = {
            VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, i, 0, 1, types[i], &ii, i < 2 ? &bi[i] : nullptr};
    vkUpdateDescriptorSets(device, 4, writes, 0, nullptr);
    ifstream file("liltoon_gpu.spv", ios::binary | ios::ate);
    if (!file) return 2;
    size_t bytes = file.tellg();
    file.seekg(0);
    vector<uint32_t> code(bytes / 4);
    file.read(reinterpret_cast<char *>(code.data()), bytes);
    VkShaderModuleCreateInfo sc{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    sc.codeSize = bytes;
    sc.pCode = code.data();
    VkShaderModule module;
    VK(vkCreateShaderModule(device, &sc, nullptr, &module));
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 1;
    pl.pSetLayouts = &layout;
    VkPipelineLayout pipelineLayout;
    VK(vkCreatePipelineLayout(device, &pl, nullptr, &pipelineLayout));
    VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.layout = pipelineLayout;
    ci.stage = {
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, module, "main"};
    VkPipeline pipeline;
    VK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &pipeline));
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cp.queueFamilyIndex = qi;
    VkCommandPool cmds;
    VK(vkCreateCommandPool(device, &cp, nullptr, &cmds));
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ca.commandPool = cmds;
    ca.commandBufferCount = 1;
    VkCommandBuffer cb;
    VK(vkAllocateCommandBuffers(device, &ca, &cb));
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VK(vkBeginCommandBuffer(cb, &begin));
    VkImageMemoryBarrier ib{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    ib.image = image;
    ib.subresourceRange = vi.subresourceRange;
    ib.srcQueueFamilyIndex = ib.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    ib.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0,
                         nullptr, 1, &ib);
    VkClearColorValue white = {{1, 1, 1, 1}};
    vkCmdClearColorImage(cb, image, ib.newLayout, &white, 1, &ib.subresourceRange);
    ib.oldLayout = ib.newLayout;
    ib.newLayout = ii.imageLayout;
    ib.srcAccessMask = ib.dstAccessMask;
    ib.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0,
                         nullptr, 1, &ib);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1, &set, 0, nullptr);
    vkCmdDispatch(cb, 1, 1, 1);
    VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_SHADER_WRITE_BIT,
                            VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0,
                         nullptr, 0, nullptr);
    VK(vkEndCommandBuffer(cb));
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cb;
    VK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
    VK(vkQueueWaitIdle(queue));
    auto result = rows + 1536;
    const V expected[] = {{1, 0, 0, 1},   {1, 0, 0, 1},   {0, 1, 0, 1},     {0, 0, 1, 1},
                          {1, 0, 2, 1},   {1, 0, 2, 1},   {.25f, 0, 0, 1},  {.25f, 0, 0, 1},
                          {1, 1, 1, 1},   {1, 1, 1, 1},   {.5f, .5f, 0, 1}, {.5f, .5f, 0, 1},
                          {1, 0, 0, .5f}, {1, 0, 0, .5f}, {1, 0, 0, 1},     {.1251f, 0, 0, 1}};
    bool ok = true;
    for (int i = 0; i < 16; i++)
    {
        auto v = result[i], w = expected[i];
        printf("%d %.4f %.4f %.4f %.4f\n", i, v.x, v.y, v.z, v.w);
        ok &= fabs(v.x - w.x) + fabs(v.y - w.y) + fabs(v.z - w.z) + fabs(v.w - w.w) < .005;
    }
    vkDestroyCommandPool(device, cmds, nullptr);
    vkDestroyPipeline(device, pipeline, nullptr);
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
    vkDestroyShaderModule(device, module, nullptr);
    vkDestroyDescriptorPool(device, pool, nullptr);
    vkDestroyDescriptorSetLayout(device, layout, nullptr);
    vkDestroySampler(device, sampler, nullptr);
    vkDestroyImageView(device, iv, nullptr);
    vkDestroyImage(device, image, nullptr);
    vkFreeMemory(device, memImage, nullptr);
    vkUnmapMemory(device, bm);
    vkDestroyBuffer(device, buf, nullptr);
    vkFreeMemory(device, bm, nullptr);
    vkDestroyDevice(device, nullptr);
    vkDestroyInstance(inst, nullptr);
    return ok ? 0 : 1;
}
