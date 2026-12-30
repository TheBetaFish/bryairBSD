/* SPDX-License-Identifier: 0BSD */
/* Written by make-vulkan.py. Change that instead. */

#include "loader.h"

VkResult VKAPI_CALL
vkAcquireDrmDisplayEXT(VkPhysicalDevice physicalDevice, int32_t drmFd,
    VkDisplayKHR display)
{
	return PHYSICAL(physicalDevice)->calls->AcquireDrmDisplayEXT(PHYSICAL(physicalDevice)->real, drmFd, display);
}

SHOWN VkResult VKAPI_CALL
vkAcquireNextImage2KHR(VkDevice device, const VkAcquireNextImageInfoKHR*
    pAcquireInfo, uint32_t* pImageIndex)
{
	return DEVICE(device)->AcquireNextImage2KHR(device, pAcquireInfo,
	    pImageIndex);
}

SHOWN VkResult VKAPI_CALL
vkAcquireNextImageKHR(VkDevice device, VkSwapchainKHR swapchain, uint64_t
    timeout, VkSemaphore semaphore, VkFence fence, uint32_t* pImageIndex)
{
	return DEVICE(device)->AcquireNextImageKHR(device, swapchain, timeout,
	    semaphore, fence, pImageIndex);
}

VkResult VKAPI_CALL
vkAcquirePerformanceConfigurationINTEL(VkDevice device, const
    VkPerformanceConfigurationAcquireInfoINTEL* pAcquireInfo,
    VkPerformanceConfigurationINTEL* pConfiguration)
{
	return DEVICE(device)->AcquirePerformanceConfigurationINTEL(device,
	    pAcquireInfo, pConfiguration);
}

VkResult VKAPI_CALL
vkAcquireProfilingLockKHR(VkDevice device, const VkAcquireProfilingLockInfoKHR*
    pInfo)
{
	return DEVICE(device)->AcquireProfilingLockKHR(device, pInfo);
}

VkResult VKAPI_CALL
vkAcquireXlibDisplayEXT(VkPhysicalDevice physicalDevice, Display* dpy,
    VkDisplayKHR display)
{
	return PHYSICAL(physicalDevice)->calls->AcquireXlibDisplayEXT(PHYSICAL(physicalDevice)->real, dpy, display);
}

SHOWN VkResult VKAPI_CALL
vkAllocateDescriptorSets(VkDevice device, const VkDescriptorSetAllocateInfo*
    pAllocateInfo, VkDescriptorSet* pDescriptorSets)
{
	return DEVICE(device)->AllocateDescriptorSets(device, pAllocateInfo,
	    pDescriptorSets);
}

SHOWN VkResult VKAPI_CALL
vkAllocateMemory(VkDevice device, const VkMemoryAllocateInfo* pAllocateInfo,
    const VkAllocationCallbacks* pAllocator, VkDeviceMemory* pMemory)
{
	return DEVICE(device)->AllocateMemory(device, pAllocateInfo, pAllocator,
	    pMemory);
}

void VKAPI_CALL
vkAntiLagUpdateAMD(VkDevice device, const VkAntiLagDataAMD* pData)
{
	DEVICE(device)->AntiLagUpdateAMD(device, pData);
}

SHOWN VkResult VKAPI_CALL
vkBeginCommandBuffer(VkCommandBuffer commandBuffer, const
    VkCommandBufferBeginInfo* pBeginInfo)
{
	return DEVICE(commandBuffer)->BeginCommandBuffer(commandBuffer,
	    pBeginInfo);
}

VkResult VKAPI_CALL
vkBindAccelerationStructureMemoryNV(VkDevice device, uint32_t bindInfoCount,
    const VkBindAccelerationStructureMemoryInfoNV* pBindInfos)
{
	return DEVICE(device)->BindAccelerationStructureMemoryNV(device,
	    bindInfoCount, pBindInfos);
}

SHOWN VkResult VKAPI_CALL
vkBindBufferMemory(VkDevice device, VkBuffer buffer, VkDeviceMemory memory,
    VkDeviceSize memoryOffset)
{
	return DEVICE(device)->BindBufferMemory(device, buffer, memory,
	    memoryOffset);
}

SHOWN VkResult VKAPI_CALL
vkBindBufferMemory2(VkDevice device, uint32_t bindInfoCount, const
    VkBindBufferMemoryInfo* pBindInfos)
{
	return DEVICE(device)->BindBufferMemory2(device, bindInfoCount,
	    pBindInfos);
}

VkResult VKAPI_CALL
vkBindBufferMemory2KHR(VkDevice device, uint32_t bindInfoCount, const
    VkBindBufferMemoryInfo* pBindInfos)
{
	return DEVICE(device)->BindBufferMemory2KHR(device, bindInfoCount,
	    pBindInfos);
}

VkResult VKAPI_CALL
vkBindDataGraphPipelineSessionMemoryARM(VkDevice device, uint32_t
    bindInfoCount, const VkBindDataGraphPipelineSessionMemoryInfoARM*
    pBindInfos)
{
	return DEVICE(device)->BindDataGraphPipelineSessionMemoryARM(device,
	    bindInfoCount, pBindInfos);
}

SHOWN VkResult VKAPI_CALL
vkBindImageMemory(VkDevice device, VkImage image, VkDeviceMemory memory,
    VkDeviceSize memoryOffset)
{
	return DEVICE(device)->BindImageMemory(device, image, memory,
	    memoryOffset);
}

SHOWN VkResult VKAPI_CALL
vkBindImageMemory2(VkDevice device, uint32_t bindInfoCount, const
    VkBindImageMemoryInfo* pBindInfos)
{
	return DEVICE(device)->BindImageMemory2(device, bindInfoCount,
	    pBindInfos);
}

VkResult VKAPI_CALL
vkBindImageMemory2KHR(VkDevice device, uint32_t bindInfoCount, const
    VkBindImageMemoryInfo* pBindInfos)
{
	return DEVICE(device)->BindImageMemory2KHR(device, bindInfoCount,
	    pBindInfos);
}

VkResult VKAPI_CALL
vkBindOpticalFlowSessionImageNV(VkDevice device, VkOpticalFlowSessionNV
    session, VkOpticalFlowSessionBindingPointNV bindingPoint, VkImageView view,
    VkImageLayout layout)
{
	return DEVICE(device)->BindOpticalFlowSessionImageNV(device, session,
	    bindingPoint, view, layout);
}

VkResult VKAPI_CALL
vkBindTensorMemoryARM(VkDevice device, uint32_t bindInfoCount, const
    VkBindTensorMemoryInfoARM* pBindInfos)
{
	return DEVICE(device)->BindTensorMemoryARM(device, bindInfoCount,
	    pBindInfos);
}

VkResult VKAPI_CALL
vkBuildAccelerationStructuresKHR(VkDevice device, VkDeferredOperationKHR
    deferredOperation, uint32_t infoCount, const
    VkAccelerationStructureBuildGeometryInfoKHR* pInfos, const
    VkAccelerationStructureBuildRangeInfoKHR* const* ppBuildRangeInfos)
{
	return DEVICE(device)->BuildAccelerationStructuresKHR(device,
	    deferredOperation, infoCount, pInfos, ppBuildRangeInfos);
}

VkResult VKAPI_CALL
vkBuildMicromapsEXT(VkDevice device, VkDeferredOperationKHR deferredOperation,
    uint32_t infoCount, const VkMicromapBuildInfoEXT* pInfos)
{
	return DEVICE(device)->BuildMicromapsEXT(device, deferredOperation, infoCount,
	    pInfos);
}

void VKAPI_CALL
vkClearShaderInstrumentationMetricsARM(VkDevice device,
    VkShaderInstrumentationARM instrumentation)
{
	DEVICE(device)->ClearShaderInstrumentationMetricsARM(device,
	    instrumentation);
}

void VKAPI_CALL
vkCmdBeginConditionalRendering2EXT(VkCommandBuffer commandBuffer, const
    VkConditionalRenderingBeginInfo2EXT* pConditionalRenderingBegin)
{
	DEVICE(commandBuffer)->CmdBeginConditionalRendering2EXT(commandBuffer,
	    pConditionalRenderingBegin);
}

void VKAPI_CALL
vkCmdBeginConditionalRenderingEXT(VkCommandBuffer commandBuffer, const
    VkConditionalRenderingBeginInfoEXT* pConditionalRenderingBegin)
{
	DEVICE(commandBuffer)->CmdBeginConditionalRenderingEXT(commandBuffer,
	    pConditionalRenderingBegin);
}

void VKAPI_CALL
vkCmdBeginCustomResolveEXT(VkCommandBuffer commandBuffer, const
    VkBeginCustomResolveInfoEXT* pBeginCustomResolveInfo)
{
	DEVICE(commandBuffer)->CmdBeginCustomResolveEXT(commandBuffer,
	    pBeginCustomResolveInfo);
}

void VKAPI_CALL
vkCmdBeginDebugUtilsLabelEXT(VkCommandBuffer commandBuffer, const
    VkDebugUtilsLabelEXT* pLabelInfo)
{
	DEVICE(commandBuffer)->CmdBeginDebugUtilsLabelEXT(commandBuffer,
	    pLabelInfo);
}

VkResult VKAPI_CALL
vkCmdBeginGpaSampleAMD(VkCommandBuffer commandBuffer, VkGpaSessionAMD
    gpaSession, const VkGpaSampleBeginInfoAMD* pGpaSampleBeginInfo, uint32_t*
    pSampleID)
{
	return DEVICE(commandBuffer)->CmdBeginGpaSampleAMD(commandBuffer, gpaSession,
	    pGpaSampleBeginInfo, pSampleID);
}

VkResult VKAPI_CALL
vkCmdBeginGpaSessionAMD(VkCommandBuffer commandBuffer, VkGpaSessionAMD
    gpaSession)
{
	return DEVICE(commandBuffer)->CmdBeginGpaSessionAMD(commandBuffer,
	    gpaSession);
}

void VKAPI_CALL
vkCmdBeginPerTileExecutionQCOM(VkCommandBuffer commandBuffer, const
    VkPerTileBeginInfoQCOM* pPerTileBeginInfo)
{
	DEVICE(commandBuffer)->CmdBeginPerTileExecutionQCOM(commandBuffer,
	    pPerTileBeginInfo);
}

SHOWN void VKAPI_CALL
vkCmdBeginQuery(VkCommandBuffer commandBuffer, VkQueryPool queryPool, uint32_t
    query, VkQueryControlFlags flags)
{
	DEVICE(commandBuffer)->CmdBeginQuery(commandBuffer, queryPool, query,
	    flags);
}

void VKAPI_CALL
vkCmdBeginQueryIndexedEXT(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
    uint32_t query, VkQueryControlFlags flags, uint32_t index)
{
	DEVICE(commandBuffer)->CmdBeginQueryIndexedEXT(commandBuffer, queryPool,
	    query, flags, index);
}

SHOWN void VKAPI_CALL
vkCmdBeginRenderPass(VkCommandBuffer commandBuffer, const
    VkRenderPassBeginInfo* pRenderPassBegin, VkSubpassContents contents)
{
	DEVICE(commandBuffer)->CmdBeginRenderPass(commandBuffer, pRenderPassBegin,
	    contents);
}

SHOWN void VKAPI_CALL
vkCmdBeginRenderPass2(VkCommandBuffer commandBuffer, const
    VkRenderPassBeginInfo* pRenderPassBegin, const VkSubpassBeginInfo*
    pSubpassBeginInfo)
{
	DEVICE(commandBuffer)->CmdBeginRenderPass2(commandBuffer, pRenderPassBegin,
	    pSubpassBeginInfo);
}

void VKAPI_CALL
vkCmdBeginRenderPass2KHR(VkCommandBuffer commandBuffer, const
    VkRenderPassBeginInfo* pRenderPassBegin, const VkSubpassBeginInfo*
    pSubpassBeginInfo)
{
	DEVICE(commandBuffer)->CmdBeginRenderPass2KHR(commandBuffer, pRenderPassBegin,
	    pSubpassBeginInfo);
}

SHOWN void VKAPI_CALL
vkCmdBeginRendering(VkCommandBuffer commandBuffer, const VkRenderingInfo*
    pRenderingInfo)
{
	DEVICE(commandBuffer)->CmdBeginRendering(commandBuffer, pRenderingInfo);
}

void VKAPI_CALL
vkCmdBeginRenderingKHR(VkCommandBuffer commandBuffer, const VkRenderingInfo*
    pRenderingInfo)
{
	DEVICE(commandBuffer)->CmdBeginRenderingKHR(commandBuffer,
	    pRenderingInfo);
}

void VKAPI_CALL
vkCmdBeginShaderInstrumentationARM(VkCommandBuffer commandBuffer,
    VkShaderInstrumentationARM instrumentation)
{
	DEVICE(commandBuffer)->CmdBeginShaderInstrumentationARM(commandBuffer,
	    instrumentation);
}

void VKAPI_CALL
vkCmdBeginTransformFeedback2EXT(VkCommandBuffer commandBuffer, uint32_t
    firstCounterRange, uint32_t counterRangeCount, const
    VkBindTransformFeedbackBuffer2InfoEXT* pCounterInfos)
{
	DEVICE(commandBuffer)->CmdBeginTransformFeedback2EXT(commandBuffer,
	    firstCounterRange, counterRangeCount, pCounterInfos);
}

void VKAPI_CALL
vkCmdBeginTransformFeedbackEXT(VkCommandBuffer commandBuffer, uint32_t
    firstCounterBuffer, uint32_t counterBufferCount, const VkBuffer*
    pCounterBuffers, const VkDeviceSize* pCounterBufferOffsets)
{
	DEVICE(commandBuffer)->CmdBeginTransformFeedbackEXT(commandBuffer,
	    firstCounterBuffer, counterBufferCount, pCounterBuffers,
	    pCounterBufferOffsets);
}

void VKAPI_CALL
vkCmdBindDescriptorBufferEmbeddedSamplers2EXT(VkCommandBuffer commandBuffer,
    const VkBindDescriptorBufferEmbeddedSamplersInfoEXT*
    pBindDescriptorBufferEmbeddedSamplersInfo)
{
	DEVICE(commandBuffer)->CmdBindDescriptorBufferEmbeddedSamplers2EXT(commandBuffer, pBindDescriptorBufferEmbeddedSamplersInfo);
}

void VKAPI_CALL
vkCmdBindDescriptorBufferEmbeddedSamplersEXT(VkCommandBuffer commandBuffer,
    VkPipelineBindPoint pipelineBindPoint, VkPipelineLayout layout, uint32_t
    set)
{
	DEVICE(commandBuffer)->CmdBindDescriptorBufferEmbeddedSamplersEXT(commandBuffer, pipelineBindPoint, layout, set);
}

void VKAPI_CALL
vkCmdBindDescriptorBuffersEXT(VkCommandBuffer commandBuffer, uint32_t
    bufferCount, const VkDescriptorBufferBindingInfoEXT* pBindingInfos)
{
	DEVICE(commandBuffer)->CmdBindDescriptorBuffersEXT(commandBuffer, bufferCount,
	    pBindingInfos);
}

SHOWN void VKAPI_CALL
vkCmdBindDescriptorSets(VkCommandBuffer commandBuffer, VkPipelineBindPoint
    pipelineBindPoint, VkPipelineLayout layout, uint32_t firstSet, uint32_t
    descriptorSetCount, const VkDescriptorSet* pDescriptorSets, uint32_t
    dynamicOffsetCount, const uint32_t* pDynamicOffsets)
{
	DEVICE(commandBuffer)->CmdBindDescriptorSets(commandBuffer, pipelineBindPoint,
	    layout, firstSet, descriptorSetCount, pDescriptorSets, dynamicOffsetCount,
	    pDynamicOffsets);
}

SHOWN void VKAPI_CALL
vkCmdBindDescriptorSets2(VkCommandBuffer commandBuffer, const
    VkBindDescriptorSetsInfo* pBindDescriptorSetsInfo)
{
	DEVICE(commandBuffer)->CmdBindDescriptorSets2(commandBuffer,
	    pBindDescriptorSetsInfo);
}

void VKAPI_CALL
vkCmdBindDescriptorSets2KHR(VkCommandBuffer commandBuffer, const
    VkBindDescriptorSetsInfo* pBindDescriptorSetsInfo)
{
	DEVICE(commandBuffer)->CmdBindDescriptorSets2KHR(commandBuffer,
	    pBindDescriptorSetsInfo);
}

SHOWN void VKAPI_CALL
vkCmdBindIndexBuffer(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkIndexType indexType)
{
	DEVICE(commandBuffer)->CmdBindIndexBuffer(commandBuffer, buffer, offset,
	    indexType);
}

SHOWN void VKAPI_CALL
vkCmdBindIndexBuffer2(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkDeviceSize size, VkIndexType indexType)
{
	DEVICE(commandBuffer)->CmdBindIndexBuffer2(commandBuffer, buffer, offset,
	    size, indexType);
}

void VKAPI_CALL
vkCmdBindIndexBuffer2KHR(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkDeviceSize size, VkIndexType indexType)
{
	DEVICE(commandBuffer)->CmdBindIndexBuffer2KHR(commandBuffer, buffer, offset,
	    size, indexType);
}

void VKAPI_CALL
vkCmdBindIndexBuffer3KHR(VkCommandBuffer commandBuffer, const
    VkBindIndexBuffer3InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdBindIndexBuffer3KHR(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdBindInvocationMaskHUAWEI(VkCommandBuffer commandBuffer, VkImageView
    imageView, VkImageLayout imageLayout)
{
	DEVICE(commandBuffer)->CmdBindInvocationMaskHUAWEI(commandBuffer, imageView,
	    imageLayout);
}

SHOWN void VKAPI_CALL
vkCmdBindPipeline(VkCommandBuffer commandBuffer, VkPipelineBindPoint
    pipelineBindPoint, VkPipeline pipeline)
{
	DEVICE(commandBuffer)->CmdBindPipeline(commandBuffer, pipelineBindPoint,
	    pipeline);
}

void VKAPI_CALL
vkCmdBindPipelineShaderGroupNV(VkCommandBuffer commandBuffer,
    VkPipelineBindPoint pipelineBindPoint, VkPipeline pipeline, uint32_t
    groupIndex)
{
	DEVICE(commandBuffer)->CmdBindPipelineShaderGroupNV(commandBuffer,
	    pipelineBindPoint, pipeline, groupIndex);
}

void VKAPI_CALL
vkCmdBindResourceHeapEXT(VkCommandBuffer commandBuffer, const
    VkBindHeapInfoEXT* pBindInfo)
{
	DEVICE(commandBuffer)->CmdBindResourceHeapEXT(commandBuffer, pBindInfo);
}

void VKAPI_CALL
vkCmdBindSamplerHeapEXT(VkCommandBuffer commandBuffer, const VkBindHeapInfoEXT*
    pBindInfo)
{
	DEVICE(commandBuffer)->CmdBindSamplerHeapEXT(commandBuffer, pBindInfo);
}

void VKAPI_CALL
vkCmdBindShadersEXT(VkCommandBuffer commandBuffer, uint32_t stageCount, const
    VkShaderStageFlagBits* pStages, const VkShaderEXT* pShaders)
{
	DEVICE(commandBuffer)->CmdBindShadersEXT(commandBuffer, stageCount, pStages,
	    pShaders);
}

void VKAPI_CALL
vkCmdBindShadingRateImageNV(VkCommandBuffer commandBuffer, VkImageView
    imageView, VkImageLayout imageLayout)
{
	DEVICE(commandBuffer)->CmdBindShadingRateImageNV(commandBuffer, imageView,
	    imageLayout);
}

void VKAPI_CALL
vkCmdBindTileMemoryQCOM(VkCommandBuffer commandBuffer, const
    VkTileMemoryBindInfoQCOM* pTileMemoryBindInfo)
{
	DEVICE(commandBuffer)->CmdBindTileMemoryQCOM(commandBuffer,
	    pTileMemoryBindInfo);
}

void VKAPI_CALL
vkCmdBindTransformFeedbackBuffers2EXT(VkCommandBuffer commandBuffer, uint32_t
    firstBinding, uint32_t bindingCount, const
    VkBindTransformFeedbackBuffer2InfoEXT* pBindingInfos)
{
	DEVICE(commandBuffer)->CmdBindTransformFeedbackBuffers2EXT(commandBuffer,
	    firstBinding, bindingCount, pBindingInfos);
}

void VKAPI_CALL
vkCmdBindTransformFeedbackBuffersEXT(VkCommandBuffer commandBuffer, uint32_t
    firstBinding, uint32_t bindingCount, const VkBuffer* pBuffers, const
    VkDeviceSize* pOffsets, const VkDeviceSize* pSizes)
{
	DEVICE(commandBuffer)->CmdBindTransformFeedbackBuffersEXT(commandBuffer,
	    firstBinding, bindingCount, pBuffers, pOffsets, pSizes);
}

SHOWN void VKAPI_CALL
vkCmdBindVertexBuffers(VkCommandBuffer commandBuffer, uint32_t firstBinding,
    uint32_t bindingCount, const VkBuffer* pBuffers, const VkDeviceSize*
    pOffsets)
{
	DEVICE(commandBuffer)->CmdBindVertexBuffers(commandBuffer, firstBinding,
	    bindingCount, pBuffers, pOffsets);
}

SHOWN void VKAPI_CALL
vkCmdBindVertexBuffers2(VkCommandBuffer commandBuffer, uint32_t firstBinding,
    uint32_t bindingCount, const VkBuffer* pBuffers, const VkDeviceSize*
    pOffsets, const VkDeviceSize* pSizes, const VkDeviceSize* pStrides)
{
	DEVICE(commandBuffer)->CmdBindVertexBuffers2(commandBuffer, firstBinding,
	    bindingCount, pBuffers, pOffsets, pSizes, pStrides);
}

void VKAPI_CALL
vkCmdBindVertexBuffers2EXT(VkCommandBuffer commandBuffer, uint32_t
    firstBinding, uint32_t bindingCount, const VkBuffer* pBuffers, const
    VkDeviceSize* pOffsets, const VkDeviceSize* pSizes, const VkDeviceSize*
    pStrides)
{
	DEVICE(commandBuffer)->CmdBindVertexBuffers2EXT(commandBuffer, firstBinding,
	    bindingCount, pBuffers, pOffsets, pSizes, pStrides);
}

void VKAPI_CALL
vkCmdBindVertexBuffers3KHR(VkCommandBuffer commandBuffer, uint32_t
    firstBinding, uint32_t bindingCount, const VkBindVertexBuffer3InfoKHR*
    pBindingInfos)
{
	DEVICE(commandBuffer)->CmdBindVertexBuffers3KHR(commandBuffer, firstBinding,
	    bindingCount, pBindingInfos);
}

SHOWN void VKAPI_CALL
vkCmdBlitImage(VkCommandBuffer commandBuffer, VkImage srcImage, VkImageLayout
    srcImageLayout, VkImage dstImage, VkImageLayout dstImageLayout, uint32_t
    regionCount, const VkImageBlit* pRegions, VkFilter filter)
{
	DEVICE(commandBuffer)->CmdBlitImage(commandBuffer, srcImage, srcImageLayout,
	    dstImage, dstImageLayout, regionCount, pRegions, filter);
}

SHOWN void VKAPI_CALL
vkCmdBlitImage2(VkCommandBuffer commandBuffer, const VkBlitImageInfo2*
    pBlitImageInfo)
{
	DEVICE(commandBuffer)->CmdBlitImage2(commandBuffer, pBlitImageInfo);
}

void VKAPI_CALL
vkCmdBlitImage2KHR(VkCommandBuffer commandBuffer, const VkBlitImageInfo2*
    pBlitImageInfo)
{
	DEVICE(commandBuffer)->CmdBlitImage2KHR(commandBuffer, pBlitImageInfo);
}

void VKAPI_CALL
vkCmdBuildAccelerationStructureNV(VkCommandBuffer commandBuffer, const
    VkAccelerationStructureInfoNV* pInfo, VkBuffer instanceData, VkDeviceSize
    instanceOffset, VkBool32 update, VkAccelerationStructureNV dst,
    VkAccelerationStructureNV src, VkBuffer scratch, VkDeviceSize scratchOffset)
{
	DEVICE(commandBuffer)->CmdBuildAccelerationStructureNV(commandBuffer, pInfo,
	    instanceData, instanceOffset, update, dst, src, scratch,
	    scratchOffset);
}

void VKAPI_CALL
vkCmdBuildAccelerationStructuresIndirectKHR(VkCommandBuffer commandBuffer,
    uint32_t infoCount, const VkAccelerationStructureBuildGeometryInfoKHR*
    pInfos, const VkDeviceAddress* pIndirectDeviceAddresses, const uint32_t*
    pIndirectStrides, const uint32_t* const* ppMaxPrimitiveCounts)
{
	DEVICE(commandBuffer)->CmdBuildAccelerationStructuresIndirectKHR(commandBuffer, infoCount, pInfos, pIndirectDeviceAddresses, pIndirectStrides, ppMaxPrimitiveCounts);
}

void VKAPI_CALL
vkCmdBuildAccelerationStructuresKHR(VkCommandBuffer commandBuffer, uint32_t
    infoCount, const VkAccelerationStructureBuildGeometryInfoKHR* pInfos, const
    VkAccelerationStructureBuildRangeInfoKHR* const* ppBuildRangeInfos)
{
	DEVICE(commandBuffer)->CmdBuildAccelerationStructuresKHR(commandBuffer,
	    infoCount, pInfos, ppBuildRangeInfos);
}

void VKAPI_CALL
vkCmdBuildClusterAccelerationStructureIndirectNV(VkCommandBuffer commandBuffer,
    const VkClusterAccelerationStructureCommandsInfoNV* pCommandInfos)
{
	DEVICE(commandBuffer)->CmdBuildClusterAccelerationStructureIndirectNV(commandBuffer, pCommandInfos);
}

void VKAPI_CALL
vkCmdBuildMicromapsEXT(VkCommandBuffer commandBuffer, uint32_t infoCount, const
    VkMicromapBuildInfoEXT* pInfos)
{
	DEVICE(commandBuffer)->CmdBuildMicromapsEXT(commandBuffer, infoCount,
	    pInfos);
}

void VKAPI_CALL
vkCmdBuildPartitionedAccelerationStructuresNV(VkCommandBuffer commandBuffer,
    const VkBuildPartitionedAccelerationStructureInfoNV* pBuildInfo)
{
	DEVICE(commandBuffer)->CmdBuildPartitionedAccelerationStructuresNV(commandBuffer, pBuildInfo);
}

SHOWN void VKAPI_CALL
vkCmdClearAttachments(VkCommandBuffer commandBuffer, uint32_t attachmentCount,
    const VkClearAttachment* pAttachments, uint32_t rectCount, const
    VkClearRect* pRects)
{
	DEVICE(commandBuffer)->CmdClearAttachments(commandBuffer, attachmentCount,
	    pAttachments, rectCount, pRects);
}

SHOWN void VKAPI_CALL
vkCmdClearColorImage(VkCommandBuffer commandBuffer, VkImage image,
    VkImageLayout imageLayout, const VkClearColorValue* pColor, uint32_t
    rangeCount, const VkImageSubresourceRange* pRanges)
{
	DEVICE(commandBuffer)->CmdClearColorImage(commandBuffer, image, imageLayout,
	    pColor, rangeCount, pRanges);
}

SHOWN void VKAPI_CALL
vkCmdClearDepthStencilImage(VkCommandBuffer commandBuffer, VkImage image,
    VkImageLayout imageLayout, const VkClearDepthStencilValue* pDepthStencil,
    uint32_t rangeCount, const VkImageSubresourceRange* pRanges)
{
	DEVICE(commandBuffer)->CmdClearDepthStencilImage(commandBuffer, image,
	    imageLayout, pDepthStencil, rangeCount, pRanges);
}

void VKAPI_CALL
vkCmdConvertCooperativeVectorMatrixEXT(VkCommandBuffer commandBuffer, uint32_t
    infoCount, const VkConvertCooperativeVectorMatrixInfoEXT* pInfos)
{
	DEVICE(commandBuffer)->CmdConvertCooperativeVectorMatrixEXT(commandBuffer,
	    infoCount, pInfos);
}

void VKAPI_CALL
vkCmdConvertCooperativeVectorMatrixNV(VkCommandBuffer commandBuffer, uint32_t
    infoCount, const VkConvertCooperativeVectorMatrixInfoEXT* pInfos)
{
	DEVICE(commandBuffer)->CmdConvertCooperativeVectorMatrixNV(commandBuffer,
	    infoCount, pInfos);
}

void VKAPI_CALL
vkCmdCopyAccelerationStructureKHR(VkCommandBuffer commandBuffer, const
    VkCopyAccelerationStructureInfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdCopyAccelerationStructureKHR(commandBuffer,
	    pInfo);
}

void VKAPI_CALL
vkCmdCopyAccelerationStructureNV(VkCommandBuffer commandBuffer,
    VkAccelerationStructureNV dst, VkAccelerationStructureNV src,
    VkCopyAccelerationStructureModeKHR mode)
{
	DEVICE(commandBuffer)->CmdCopyAccelerationStructureNV(commandBuffer, dst, src,
	    mode);
}

void VKAPI_CALL
vkCmdCopyAccelerationStructureToMemoryKHR(VkCommandBuffer commandBuffer, const
    VkCopyAccelerationStructureToMemoryInfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdCopyAccelerationStructureToMemoryKHR(commandBuffer,
	    pInfo);
}

SHOWN void VKAPI_CALL
vkCmdCopyBuffer(VkCommandBuffer commandBuffer, VkBuffer srcBuffer, VkBuffer
    dstBuffer, uint32_t regionCount, const VkBufferCopy* pRegions)
{
	DEVICE(commandBuffer)->CmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer,
	    regionCount, pRegions);
}

SHOWN void VKAPI_CALL
vkCmdCopyBuffer2(VkCommandBuffer commandBuffer, const VkCopyBufferInfo2*
    pCopyBufferInfo)
{
	DEVICE(commandBuffer)->CmdCopyBuffer2(commandBuffer, pCopyBufferInfo);
}

void VKAPI_CALL
vkCmdCopyBuffer2KHR(VkCommandBuffer commandBuffer, const VkCopyBufferInfo2*
    pCopyBufferInfo)
{
	DEVICE(commandBuffer)->CmdCopyBuffer2KHR(commandBuffer,
	    pCopyBufferInfo);
}

SHOWN void VKAPI_CALL
vkCmdCopyBufferToImage(VkCommandBuffer commandBuffer, VkBuffer srcBuffer,
    VkImage dstImage, VkImageLayout dstImageLayout, uint32_t regionCount, const
    VkBufferImageCopy* pRegions)
{
	DEVICE(commandBuffer)->CmdCopyBufferToImage(commandBuffer, srcBuffer,
	    dstImage, dstImageLayout, regionCount, pRegions);
}

SHOWN void VKAPI_CALL
vkCmdCopyBufferToImage2(VkCommandBuffer commandBuffer, const
    VkCopyBufferToImageInfo2* pCopyBufferToImageInfo)
{
	DEVICE(commandBuffer)->CmdCopyBufferToImage2(commandBuffer,
	    pCopyBufferToImageInfo);
}

void VKAPI_CALL
vkCmdCopyBufferToImage2KHR(VkCommandBuffer commandBuffer, const
    VkCopyBufferToImageInfo2* pCopyBufferToImageInfo)
{
	DEVICE(commandBuffer)->CmdCopyBufferToImage2KHR(commandBuffer,
	    pCopyBufferToImageInfo);
}

void VKAPI_CALL
vkCmdCopyGpaSessionResultsAMD(VkCommandBuffer commandBuffer, VkGpaSessionAMD
    gpaSession)
{
	DEVICE(commandBuffer)->CmdCopyGpaSessionResultsAMD(commandBuffer,
	    gpaSession);
}

SHOWN void VKAPI_CALL
vkCmdCopyImage(VkCommandBuffer commandBuffer, VkImage srcImage, VkImageLayout
    srcImageLayout, VkImage dstImage, VkImageLayout dstImageLayout, uint32_t
    regionCount, const VkImageCopy* pRegions)
{
	DEVICE(commandBuffer)->CmdCopyImage(commandBuffer, srcImage, srcImageLayout,
	    dstImage, dstImageLayout, regionCount, pRegions);
}

SHOWN void VKAPI_CALL
vkCmdCopyImage2(VkCommandBuffer commandBuffer, const VkCopyImageInfo2*
    pCopyImageInfo)
{
	DEVICE(commandBuffer)->CmdCopyImage2(commandBuffer, pCopyImageInfo);
}

void VKAPI_CALL
vkCmdCopyImage2KHR(VkCommandBuffer commandBuffer, const VkCopyImageInfo2*
    pCopyImageInfo)
{
	DEVICE(commandBuffer)->CmdCopyImage2KHR(commandBuffer, pCopyImageInfo);
}

SHOWN void VKAPI_CALL
vkCmdCopyImageToBuffer(VkCommandBuffer commandBuffer, VkImage srcImage,
    VkImageLayout srcImageLayout, VkBuffer dstBuffer, uint32_t regionCount,
    const VkBufferImageCopy* pRegions)
{
	DEVICE(commandBuffer)->CmdCopyImageToBuffer(commandBuffer, srcImage,
	    srcImageLayout, dstBuffer, regionCount, pRegions);
}

SHOWN void VKAPI_CALL
vkCmdCopyImageToBuffer2(VkCommandBuffer commandBuffer, const
    VkCopyImageToBufferInfo2* pCopyImageToBufferInfo)
{
	DEVICE(commandBuffer)->CmdCopyImageToBuffer2(commandBuffer,
	    pCopyImageToBufferInfo);
}

void VKAPI_CALL
vkCmdCopyImageToBuffer2KHR(VkCommandBuffer commandBuffer, const
    VkCopyImageToBufferInfo2* pCopyImageToBufferInfo)
{
	DEVICE(commandBuffer)->CmdCopyImageToBuffer2KHR(commandBuffer,
	    pCopyImageToBufferInfo);
}

void VKAPI_CALL
vkCmdCopyImageToMemoryKHR(VkCommandBuffer commandBuffer, const
    VkCopyDeviceMemoryImageInfoKHR* pCopyMemoryInfo)
{
	DEVICE(commandBuffer)->CmdCopyImageToMemoryKHR(commandBuffer,
	    pCopyMemoryInfo);
}

void VKAPI_CALL
vkCmdCopyMemoryIndirectKHR(VkCommandBuffer commandBuffer, const
    VkCopyMemoryIndirectInfoKHR* pCopyMemoryIndirectInfo)
{
	DEVICE(commandBuffer)->CmdCopyMemoryIndirectKHR(commandBuffer,
	    pCopyMemoryIndirectInfo);
}

void VKAPI_CALL
vkCmdCopyMemoryIndirectNV(VkCommandBuffer commandBuffer, VkDeviceAddress
    copyBufferAddress, uint32_t copyCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdCopyMemoryIndirectNV(commandBuffer,
	    copyBufferAddress, copyCount, stride);
}

void VKAPI_CALL
vkCmdCopyMemoryKHR(VkCommandBuffer commandBuffer, const
    VkCopyDeviceMemoryInfoKHR* pCopyMemoryInfo)
{
	DEVICE(commandBuffer)->CmdCopyMemoryKHR(commandBuffer, pCopyMemoryInfo);
}

void VKAPI_CALL
vkCmdCopyMemoryToAccelerationStructureKHR(VkCommandBuffer commandBuffer, const
    VkCopyMemoryToAccelerationStructureInfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdCopyMemoryToAccelerationStructureKHR(commandBuffer,
	    pInfo);
}

void VKAPI_CALL
vkCmdCopyMemoryToImageIndirectKHR(VkCommandBuffer commandBuffer, const
    VkCopyMemoryToImageIndirectInfoKHR* pCopyMemoryToImageIndirectInfo)
{
	DEVICE(commandBuffer)->CmdCopyMemoryToImageIndirectKHR(commandBuffer,
	    pCopyMemoryToImageIndirectInfo);
}

void VKAPI_CALL
vkCmdCopyMemoryToImageIndirectNV(VkCommandBuffer commandBuffer, VkDeviceAddress
    copyBufferAddress, uint32_t copyCount, uint32_t stride, VkImage dstImage,
    VkImageLayout dstImageLayout, const VkImageSubresourceLayers*
    pImageSubresources)
{
	DEVICE(commandBuffer)->CmdCopyMemoryToImageIndirectNV(commandBuffer,
	    copyBufferAddress, copyCount, stride, dstImage, dstImageLayout,
	    pImageSubresources);
}

void VKAPI_CALL
vkCmdCopyMemoryToImageKHR(VkCommandBuffer commandBuffer, const
    VkCopyDeviceMemoryImageInfoKHR* pCopyMemoryInfo)
{
	DEVICE(commandBuffer)->CmdCopyMemoryToImageKHR(commandBuffer,
	    pCopyMemoryInfo);
}

void VKAPI_CALL
vkCmdCopyMemoryToMicromapEXT(VkCommandBuffer commandBuffer, const
    VkCopyMemoryToMicromapInfoEXT* pInfo)
{
	DEVICE(commandBuffer)->CmdCopyMemoryToMicromapEXT(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdCopyMicromapEXT(VkCommandBuffer commandBuffer, const
    VkCopyMicromapInfoEXT* pInfo)
{
	DEVICE(commandBuffer)->CmdCopyMicromapEXT(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdCopyMicromapToMemoryEXT(VkCommandBuffer commandBuffer, const
    VkCopyMicromapToMemoryInfoEXT* pInfo)
{
	DEVICE(commandBuffer)->CmdCopyMicromapToMemoryEXT(commandBuffer, pInfo);
}

SHOWN void VKAPI_CALL
vkCmdCopyQueryPoolResults(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
    uint32_t firstQuery, uint32_t queryCount, VkBuffer dstBuffer, VkDeviceSize
    dstOffset, VkDeviceSize stride, VkQueryResultFlags flags)
{
	DEVICE(commandBuffer)->CmdCopyQueryPoolResults(commandBuffer, queryPool,
	    firstQuery, queryCount, dstBuffer, dstOffset, stride, flags);
}

void VKAPI_CALL
vkCmdCopyQueryPoolResultsToMemoryKHR(VkCommandBuffer commandBuffer, VkQueryPool
    queryPool, uint32_t firstQuery, uint32_t queryCount, const
    VkStridedDeviceAddressRangeKHR* pDstRange, VkAddressCommandFlagsKHR
    dstFlags, VkQueryResultFlags queryResultFlags)
{
	DEVICE(commandBuffer)->CmdCopyQueryPoolResultsToMemoryKHR(commandBuffer,
	    queryPool, firstQuery, queryCount, pDstRange, dstFlags,
	    queryResultFlags);
}

void VKAPI_CALL
vkCmdCopyTensorARM(VkCommandBuffer commandBuffer, const VkCopyTensorInfoARM*
    pCopyTensorInfo)
{
	DEVICE(commandBuffer)->CmdCopyTensorARM(commandBuffer, pCopyTensorInfo);
}

void VKAPI_CALL
vkCmdCuLaunchKernelNVX(VkCommandBuffer commandBuffer, const VkCuLaunchInfoNVX*
    pLaunchInfo)
{
	DEVICE(commandBuffer)->CmdCuLaunchKernelNVX(commandBuffer, pLaunchInfo);
}

void VKAPI_CALL
vkCmdDebugMarkerBeginEXT(VkCommandBuffer commandBuffer, const
    VkDebugMarkerMarkerInfoEXT* pMarkerInfo)
{
	DEVICE(commandBuffer)->CmdDebugMarkerBeginEXT(commandBuffer,
	    pMarkerInfo);
}

void VKAPI_CALL
vkCmdDebugMarkerEndEXT(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdDebugMarkerEndEXT(commandBuffer);
}

void VKAPI_CALL
vkCmdDebugMarkerInsertEXT(VkCommandBuffer commandBuffer, const
    VkDebugMarkerMarkerInfoEXT* pMarkerInfo)
{
	DEVICE(commandBuffer)->CmdDebugMarkerInsertEXT(commandBuffer,
	    pMarkerInfo);
}

void VKAPI_CALL
vkCmdDecompressMemoryEXT(VkCommandBuffer commandBuffer, const
    VkDecompressMemoryInfoEXT* pDecompressMemoryInfoEXT)
{
	DEVICE(commandBuffer)->CmdDecompressMemoryEXT(commandBuffer,
	    pDecompressMemoryInfoEXT);
}

void VKAPI_CALL
vkCmdDecompressMemoryIndirectCountEXT(VkCommandBuffer commandBuffer,
    VkMemoryDecompressionMethodFlagsEXT decompressionMethod, VkDeviceAddress
    indirectCommandsAddress, VkDeviceAddress indirectCommandsCountAddress,
    uint32_t maxDecompressionCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDecompressMemoryIndirectCountEXT(commandBuffer,
	    decompressionMethod, indirectCommandsAddress,
	    indirectCommandsCountAddress, maxDecompressionCount, stride);
}

void VKAPI_CALL
vkCmdDecompressMemoryIndirectCountNV(VkCommandBuffer commandBuffer,
    VkDeviceAddress indirectCommandsAddress, VkDeviceAddress
    indirectCommandsCountAddress, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDecompressMemoryIndirectCountNV(commandBuffer,
	    indirectCommandsAddress, indirectCommandsCountAddress, stride);
}

void VKAPI_CALL
vkCmdDecompressMemoryNV(VkCommandBuffer commandBuffer, uint32_t
    decompressRegionCount, const VkDecompressMemoryRegionNV*
    pDecompressMemoryRegions)
{
	DEVICE(commandBuffer)->CmdDecompressMemoryNV(commandBuffer,
	    decompressRegionCount, pDecompressMemoryRegions);
}

SHOWN void VKAPI_CALL
vkCmdDispatch(VkCommandBuffer commandBuffer, uint32_t groupCountX, uint32_t
    groupCountY, uint32_t groupCountZ)
{
	DEVICE(commandBuffer)->CmdDispatch(commandBuffer, groupCountX, groupCountY,
	    groupCountZ);
}

SHOWN void VKAPI_CALL
vkCmdDispatchBase(VkCommandBuffer commandBuffer, uint32_t baseGroupX, uint32_t
    baseGroupY, uint32_t baseGroupZ, uint32_t groupCountX, uint32_t
    groupCountY, uint32_t groupCountZ)
{
	DEVICE(commandBuffer)->CmdDispatchBase(commandBuffer, baseGroupX, baseGroupY,
	    baseGroupZ, groupCountX, groupCountY, groupCountZ);
}

void VKAPI_CALL
vkCmdDispatchBaseKHR(VkCommandBuffer commandBuffer, uint32_t baseGroupX,
    uint32_t baseGroupY, uint32_t baseGroupZ, uint32_t groupCountX, uint32_t
    groupCountY, uint32_t groupCountZ)
{
	DEVICE(commandBuffer)->CmdDispatchBaseKHR(commandBuffer, baseGroupX,
	    baseGroupY, baseGroupZ, groupCountX, groupCountY, groupCountZ);
}

void VKAPI_CALL
vkCmdDispatchDataGraphARM(VkCommandBuffer commandBuffer,
    VkDataGraphPipelineSessionARM session, const
    VkDataGraphPipelineDispatchInfoARM* pInfo)
{
	DEVICE(commandBuffer)->CmdDispatchDataGraphARM(commandBuffer, session,
	    pInfo);
}

SHOWN void VKAPI_CALL
vkCmdDispatchIndirect(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset)
{
	DEVICE(commandBuffer)->CmdDispatchIndirect(commandBuffer, buffer,
	    offset);
}

void VKAPI_CALL
vkCmdDispatchIndirect2KHR(VkCommandBuffer commandBuffer, const
    VkDispatchIndirect2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDispatchIndirect2KHR(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdDispatchTileQCOM(VkCommandBuffer commandBuffer, const
    VkDispatchTileInfoQCOM* pDispatchTileInfo)
{
	DEVICE(commandBuffer)->CmdDispatchTileQCOM(commandBuffer,
	    pDispatchTileInfo);
}

SHOWN void VKAPI_CALL
vkCmdDraw(VkCommandBuffer commandBuffer, uint32_t vertexCount, uint32_t
    instanceCount, uint32_t firstVertex, uint32_t firstInstance)
{
	DEVICE(commandBuffer)->CmdDraw(commandBuffer, vertexCount, instanceCount,
	    firstVertex, firstInstance);
}

void VKAPI_CALL
vkCmdDrawClusterHUAWEI(VkCommandBuffer commandBuffer, uint32_t groupCountX,
    uint32_t groupCountY, uint32_t groupCountZ)
{
	DEVICE(commandBuffer)->CmdDrawClusterHUAWEI(commandBuffer, groupCountX,
	    groupCountY, groupCountZ);
}

void VKAPI_CALL
vkCmdDrawClusterIndirectHUAWEI(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset)
{
	DEVICE(commandBuffer)->CmdDrawClusterIndirectHUAWEI(commandBuffer, buffer,
	    offset);
}

SHOWN void VKAPI_CALL
vkCmdDrawIndexed(VkCommandBuffer commandBuffer, uint32_t indexCount, uint32_t
    instanceCount, uint32_t firstIndex, int32_t vertexOffset, uint32_t
    firstInstance)
{
	DEVICE(commandBuffer)->CmdDrawIndexed(commandBuffer, indexCount,
	    instanceCount, firstIndex, vertexOffset, firstInstance);
}

SHOWN void VKAPI_CALL
vkCmdDrawIndexedIndirect(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, uint32_t drawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndexedIndirect(commandBuffer, buffer, offset,
	    drawCount, stride);
}

void VKAPI_CALL
vkCmdDrawIndexedIndirect2KHR(VkCommandBuffer commandBuffer, const
    VkDrawIndirect2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDrawIndexedIndirect2KHR(commandBuffer, pInfo);
}

SHOWN void VKAPI_CALL
vkCmdDrawIndexedIndirectCount(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize countBufferOffset,
    uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndexedIndirectCount(commandBuffer, buffer,
	    offset, countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawIndexedIndirectCount2KHR(VkCommandBuffer commandBuffer, const
    VkDrawIndirectCount2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDrawIndexedIndirectCount2KHR(commandBuffer,
	    pInfo);
}

void VKAPI_CALL
vkCmdDrawIndexedIndirectCountAMD(VkCommandBuffer commandBuffer, VkBuffer
    buffer, VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize
    countBufferOffset, uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndexedIndirectCountAMD(commandBuffer, buffer,
	    offset, countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawIndexedIndirectCountKHR(VkCommandBuffer commandBuffer, VkBuffer
    buffer, VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize
    countBufferOffset, uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndexedIndirectCountKHR(commandBuffer, buffer,
	    offset, countBuffer, countBufferOffset, maxDrawCount, stride);
}

SHOWN void VKAPI_CALL
vkCmdDrawIndirect(VkCommandBuffer commandBuffer, VkBuffer buffer, VkDeviceSize
    offset, uint32_t drawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndirect(commandBuffer, buffer, offset,
	    drawCount, stride);
}

void VKAPI_CALL
vkCmdDrawIndirect2KHR(VkCommandBuffer commandBuffer, const
    VkDrawIndirect2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDrawIndirect2KHR(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdDrawIndirectByteCount2EXT(VkCommandBuffer commandBuffer, uint32_t
    instanceCount, uint32_t firstInstance, const
    VkBindTransformFeedbackBuffer2InfoEXT* pCounterInfo, uint32_t
    counterOffset, uint32_t vertexStride)
{
	DEVICE(commandBuffer)->CmdDrawIndirectByteCount2EXT(commandBuffer,
	    instanceCount, firstInstance, pCounterInfo, counterOffset,
	    vertexStride);
}

void VKAPI_CALL
vkCmdDrawIndirectByteCountEXT(VkCommandBuffer commandBuffer, uint32_t
    instanceCount, uint32_t firstInstance, VkBuffer counterBuffer, VkDeviceSize
    counterBufferOffset, uint32_t counterOffset, uint32_t vertexStride)
{
	DEVICE(commandBuffer)->CmdDrawIndirectByteCountEXT(commandBuffer,
	    instanceCount, firstInstance, counterBuffer, counterBufferOffset,
	    counterOffset, vertexStride);
}

SHOWN void VKAPI_CALL
vkCmdDrawIndirectCount(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize countBufferOffset,
    uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndirectCount(commandBuffer, buffer, offset,
	    countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawIndirectCount2KHR(VkCommandBuffer commandBuffer, const
    VkDrawIndirectCount2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDrawIndirectCount2KHR(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdDrawIndirectCountAMD(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize countBufferOffset,
    uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndirectCountAMD(commandBuffer, buffer, offset,
	    countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawIndirectCountKHR(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize countBufferOffset,
    uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawIndirectCountKHR(commandBuffer, buffer, offset,
	    countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawMeshTasksEXT(VkCommandBuffer commandBuffer, uint32_t groupCountX,
    uint32_t groupCountY, uint32_t groupCountZ)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksEXT(commandBuffer, groupCountX,
	    groupCountY, groupCountZ);
}

void VKAPI_CALL
vkCmdDrawMeshTasksIndirect2EXT(VkCommandBuffer commandBuffer, const
    VkDrawIndirect2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksIndirect2EXT(commandBuffer,
	    pInfo);
}

void VKAPI_CALL
vkCmdDrawMeshTasksIndirectCount2EXT(VkCommandBuffer commandBuffer, const
    VkDrawIndirectCount2InfoKHR* pInfo)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksIndirectCount2EXT(commandBuffer,
	    pInfo);
}

void VKAPI_CALL
vkCmdDrawMeshTasksIndirectCountEXT(VkCommandBuffer commandBuffer, VkBuffer
    buffer, VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize
    countBufferOffset, uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksIndirectCountEXT(commandBuffer, buffer,
	    offset, countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawMeshTasksIndirectCountNV(VkCommandBuffer commandBuffer, VkBuffer
    buffer, VkDeviceSize offset, VkBuffer countBuffer, VkDeviceSize
    countBufferOffset, uint32_t maxDrawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksIndirectCountNV(commandBuffer, buffer,
	    offset, countBuffer, countBufferOffset, maxDrawCount, stride);
}

void VKAPI_CALL
vkCmdDrawMeshTasksIndirectEXT(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, uint32_t drawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksIndirectEXT(commandBuffer, buffer,
	    offset, drawCount, stride);
}

void VKAPI_CALL
vkCmdDrawMeshTasksIndirectNV(VkCommandBuffer commandBuffer, VkBuffer buffer,
    VkDeviceSize offset, uint32_t drawCount, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksIndirectNV(commandBuffer, buffer,
	    offset, drawCount, stride);
}

void VKAPI_CALL
vkCmdDrawMeshTasksNV(VkCommandBuffer commandBuffer, uint32_t taskCount,
    uint32_t firstTask)
{
	DEVICE(commandBuffer)->CmdDrawMeshTasksNV(commandBuffer, taskCount,
	    firstTask);
}

void VKAPI_CALL
vkCmdDrawMultiEXT(VkCommandBuffer commandBuffer, uint32_t drawCount, const
    VkMultiDrawInfoEXT* pVertexInfo, uint32_t instanceCount, uint32_t
    firstInstance, uint32_t stride)
{
	DEVICE(commandBuffer)->CmdDrawMultiEXT(commandBuffer, drawCount, pVertexInfo,
	    instanceCount, firstInstance, stride);
}

void VKAPI_CALL
vkCmdDrawMultiIndexedEXT(VkCommandBuffer commandBuffer, uint32_t drawCount,
    const VkMultiDrawIndexedInfoEXT* pIndexInfo, uint32_t instanceCount,
    uint32_t firstInstance, uint32_t stride, const int32_t* pVertexOffset)
{
	DEVICE(commandBuffer)->CmdDrawMultiIndexedEXT(commandBuffer, drawCount,
	    pIndexInfo, instanceCount, firstInstance, stride, pVertexOffset);
}

void VKAPI_CALL
vkCmdEndConditionalRenderingEXT(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdEndConditionalRenderingEXT(commandBuffer);
}

void VKAPI_CALL
vkCmdEndDebugUtilsLabelEXT(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdEndDebugUtilsLabelEXT(commandBuffer);
}

void VKAPI_CALL
vkCmdEndGpaSampleAMD(VkCommandBuffer commandBuffer, VkGpaSessionAMD gpaSession,
    uint32_t sampleID)
{
	DEVICE(commandBuffer)->CmdEndGpaSampleAMD(commandBuffer, gpaSession,
	    sampleID);
}

VkResult VKAPI_CALL
vkCmdEndGpaSessionAMD(VkCommandBuffer commandBuffer, VkGpaSessionAMD gpaSession)
{
	return DEVICE(commandBuffer)->CmdEndGpaSessionAMD(commandBuffer,
	    gpaSession);
}

void VKAPI_CALL
vkCmdEndPerTileExecutionQCOM(VkCommandBuffer commandBuffer, const
    VkPerTileEndInfoQCOM* pPerTileEndInfo)
{
	DEVICE(commandBuffer)->CmdEndPerTileExecutionQCOM(commandBuffer,
	    pPerTileEndInfo);
}

SHOWN void VKAPI_CALL
vkCmdEndQuery(VkCommandBuffer commandBuffer, VkQueryPool queryPool, uint32_t
    query)
{
	DEVICE(commandBuffer)->CmdEndQuery(commandBuffer, queryPool, query);
}

void VKAPI_CALL
vkCmdEndQueryIndexedEXT(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
    uint32_t query, uint32_t index)
{
	DEVICE(commandBuffer)->CmdEndQueryIndexedEXT(commandBuffer, queryPool, query,
	    index);
}

SHOWN void VKAPI_CALL
vkCmdEndRenderPass(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdEndRenderPass(commandBuffer);
}

SHOWN void VKAPI_CALL
vkCmdEndRenderPass2(VkCommandBuffer commandBuffer, const VkSubpassEndInfo*
    pSubpassEndInfo)
{
	DEVICE(commandBuffer)->CmdEndRenderPass2(commandBuffer,
	    pSubpassEndInfo);
}

void VKAPI_CALL
vkCmdEndRenderPass2KHR(VkCommandBuffer commandBuffer, const VkSubpassEndInfo*
    pSubpassEndInfo)
{
	DEVICE(commandBuffer)->CmdEndRenderPass2KHR(commandBuffer,
	    pSubpassEndInfo);
}

SHOWN void VKAPI_CALL
vkCmdEndRendering(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdEndRendering(commandBuffer);
}

void VKAPI_CALL
vkCmdEndRendering2EXT(VkCommandBuffer commandBuffer, const
    VkRenderingEndInfoKHR* pRenderingEndInfo)
{
	DEVICE(commandBuffer)->CmdEndRendering2EXT(commandBuffer,
	    pRenderingEndInfo);
}

void VKAPI_CALL
vkCmdEndRendering2KHR(VkCommandBuffer commandBuffer, const
    VkRenderingEndInfoKHR* pRenderingEndInfo)
{
	DEVICE(commandBuffer)->CmdEndRendering2KHR(commandBuffer,
	    pRenderingEndInfo);
}

void VKAPI_CALL
vkCmdEndRenderingKHR(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdEndRenderingKHR(commandBuffer);
}

void VKAPI_CALL
vkCmdEndShaderInstrumentationARM(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdEndShaderInstrumentationARM(commandBuffer);
}

void VKAPI_CALL
vkCmdEndTransformFeedback2EXT(VkCommandBuffer commandBuffer, uint32_t
    firstCounterRange, uint32_t counterRangeCount, const
    VkBindTransformFeedbackBuffer2InfoEXT* pCounterInfos)
{
	DEVICE(commandBuffer)->CmdEndTransformFeedback2EXT(commandBuffer,
	    firstCounterRange, counterRangeCount, pCounterInfos);
}

void VKAPI_CALL
vkCmdEndTransformFeedbackEXT(VkCommandBuffer commandBuffer, uint32_t
    firstCounterBuffer, uint32_t counterBufferCount, const VkBuffer*
    pCounterBuffers, const VkDeviceSize* pCounterBufferOffsets)
{
	DEVICE(commandBuffer)->CmdEndTransformFeedbackEXT(commandBuffer,
	    firstCounterBuffer, counterBufferCount, pCounterBuffers,
	    pCounterBufferOffsets);
}

SHOWN void VKAPI_CALL
vkCmdExecuteCommands(VkCommandBuffer commandBuffer, uint32_t
    commandBufferCount, const VkCommandBuffer* pCommandBuffers)
{
	DEVICE(commandBuffer)->CmdExecuteCommands(commandBuffer, commandBufferCount,
	    pCommandBuffers);
}

void VKAPI_CALL
vkCmdExecuteGeneratedCommandsEXT(VkCommandBuffer commandBuffer, VkBool32
    isPreprocessed, const VkGeneratedCommandsInfoEXT* pGeneratedCommandsInfo)
{
	DEVICE(commandBuffer)->CmdExecuteGeneratedCommandsEXT(commandBuffer,
	    isPreprocessed, pGeneratedCommandsInfo);
}

void VKAPI_CALL
vkCmdExecuteGeneratedCommandsNV(VkCommandBuffer commandBuffer, VkBool32
    isPreprocessed, const VkGeneratedCommandsInfoNV* pGeneratedCommandsInfo)
{
	DEVICE(commandBuffer)->CmdExecuteGeneratedCommandsNV(commandBuffer,
	    isPreprocessed, pGeneratedCommandsInfo);
}

SHOWN void VKAPI_CALL
vkCmdFillBuffer(VkCommandBuffer commandBuffer, VkBuffer dstBuffer, VkDeviceSize
    dstOffset, VkDeviceSize size, uint32_t data)
{
	DEVICE(commandBuffer)->CmdFillBuffer(commandBuffer, dstBuffer, dstOffset,
	    size, data);
}

void VKAPI_CALL
vkCmdFillMemoryKHR(VkCommandBuffer commandBuffer, const
    VkDeviceAddressRangeKHR* pDstRange, VkAddressCommandFlagsKHR dstFlags,
    uint32_t data)
{
	DEVICE(commandBuffer)->CmdFillMemoryKHR(commandBuffer, pDstRange, dstFlags,
	    data);
}

void VKAPI_CALL
vkCmdInsertDebugUtilsLabelEXT(VkCommandBuffer commandBuffer, const
    VkDebugUtilsLabelEXT* pLabelInfo)
{
	DEVICE(commandBuffer)->CmdInsertDebugUtilsLabelEXT(commandBuffer,
	    pLabelInfo);
}

SHOWN void VKAPI_CALL
vkCmdNextSubpass(VkCommandBuffer commandBuffer, VkSubpassContents contents)
{
	DEVICE(commandBuffer)->CmdNextSubpass(commandBuffer, contents);
}

SHOWN void VKAPI_CALL
vkCmdNextSubpass2(VkCommandBuffer commandBuffer, const VkSubpassBeginInfo*
    pSubpassBeginInfo, const VkSubpassEndInfo* pSubpassEndInfo)
{
	DEVICE(commandBuffer)->CmdNextSubpass2(commandBuffer, pSubpassBeginInfo,
	    pSubpassEndInfo);
}

void VKAPI_CALL
vkCmdNextSubpass2KHR(VkCommandBuffer commandBuffer, const VkSubpassBeginInfo*
    pSubpassBeginInfo, const VkSubpassEndInfo* pSubpassEndInfo)
{
	DEVICE(commandBuffer)->CmdNextSubpass2KHR(commandBuffer, pSubpassBeginInfo,
	    pSubpassEndInfo);
}

void VKAPI_CALL
vkCmdOpticalFlowExecuteNV(VkCommandBuffer commandBuffer, VkOpticalFlowSessionNV
    session, const VkOpticalFlowExecuteInfoNV* pExecuteInfo)
{
	DEVICE(commandBuffer)->CmdOpticalFlowExecuteNV(commandBuffer, session,
	    pExecuteInfo);
}

SHOWN void VKAPI_CALL
vkCmdPipelineBarrier(VkCommandBuffer commandBuffer, VkPipelineStageFlags
    srcStageMask, VkPipelineStageFlags dstStageMask, VkDependencyFlags
    dependencyFlags, uint32_t memoryBarrierCount, const VkMemoryBarrier*
    pMemoryBarriers, uint32_t bufferMemoryBarrierCount, const
    VkBufferMemoryBarrier* pBufferMemoryBarriers, uint32_t
    imageMemoryBarrierCount, const VkImageMemoryBarrier* pImageMemoryBarriers)
{
	DEVICE(commandBuffer)->CmdPipelineBarrier(commandBuffer, srcStageMask,
	    dstStageMask, dependencyFlags, memoryBarrierCount, pMemoryBarriers,
	    bufferMemoryBarrierCount, pBufferMemoryBarriers, imageMemoryBarrierCount,
	    pImageMemoryBarriers);
}

SHOWN void VKAPI_CALL
vkCmdPipelineBarrier2(VkCommandBuffer commandBuffer, const VkDependencyInfo*
    pDependencyInfo)
{
	DEVICE(commandBuffer)->CmdPipelineBarrier2(commandBuffer,
	    pDependencyInfo);
}

void VKAPI_CALL
vkCmdPipelineBarrier2KHR(VkCommandBuffer commandBuffer, const VkDependencyInfo*
    pDependencyInfo)
{
	DEVICE(commandBuffer)->CmdPipelineBarrier2KHR(commandBuffer,
	    pDependencyInfo);
}

void VKAPI_CALL
vkCmdPreprocessGeneratedCommandsEXT(VkCommandBuffer commandBuffer, const
    VkGeneratedCommandsInfoEXT* pGeneratedCommandsInfo, VkCommandBuffer
    stateCommandBuffer)
{
	DEVICE(commandBuffer)->CmdPreprocessGeneratedCommandsEXT(commandBuffer,
	    pGeneratedCommandsInfo, stateCommandBuffer);
}

void VKAPI_CALL
vkCmdPreprocessGeneratedCommandsNV(VkCommandBuffer commandBuffer, const
    VkGeneratedCommandsInfoNV* pGeneratedCommandsInfo)
{
	DEVICE(commandBuffer)->CmdPreprocessGeneratedCommandsNV(commandBuffer,
	    pGeneratedCommandsInfo);
}

SHOWN void VKAPI_CALL
vkCmdPushConstants(VkCommandBuffer commandBuffer, VkPipelineLayout layout,
    VkShaderStageFlags stageFlags, uint32_t offset, uint32_t size, const void*
    pValues)
{
	DEVICE(commandBuffer)->CmdPushConstants(commandBuffer, layout, stageFlags,
	    offset, size, pValues);
}

SHOWN void VKAPI_CALL
vkCmdPushConstants2(VkCommandBuffer commandBuffer, const VkPushConstantsInfo*
    pPushConstantsInfo)
{
	DEVICE(commandBuffer)->CmdPushConstants2(commandBuffer,
	    pPushConstantsInfo);
}

void VKAPI_CALL
vkCmdPushConstants2KHR(VkCommandBuffer commandBuffer, const
    VkPushConstantsInfo* pPushConstantsInfo)
{
	DEVICE(commandBuffer)->CmdPushConstants2KHR(commandBuffer,
	    pPushConstantsInfo);
}

void VKAPI_CALL
vkCmdPushDataEXT(VkCommandBuffer commandBuffer, const VkPushDataInfoEXT*
    pPushDataInfo)
{
	DEVICE(commandBuffer)->CmdPushDataEXT(commandBuffer, pPushDataInfo);
}

SHOWN void VKAPI_CALL
vkCmdPushDescriptorSet(VkCommandBuffer commandBuffer, VkPipelineBindPoint
    pipelineBindPoint, VkPipelineLayout layout, uint32_t set, uint32_t
    descriptorWriteCount, const VkWriteDescriptorSet* pDescriptorWrites)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSet(commandBuffer, pipelineBindPoint,
	    layout, set, descriptorWriteCount, pDescriptorWrites);
}

SHOWN void VKAPI_CALL
vkCmdPushDescriptorSet2(VkCommandBuffer commandBuffer, const
    VkPushDescriptorSetInfo* pPushDescriptorSetInfo)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSet2(commandBuffer,
	    pPushDescriptorSetInfo);
}

void VKAPI_CALL
vkCmdPushDescriptorSet2KHR(VkCommandBuffer commandBuffer, const
    VkPushDescriptorSetInfo* pPushDescriptorSetInfo)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSet2KHR(commandBuffer,
	    pPushDescriptorSetInfo);
}

void VKAPI_CALL
vkCmdPushDescriptorSetKHR(VkCommandBuffer commandBuffer, VkPipelineBindPoint
    pipelineBindPoint, VkPipelineLayout layout, uint32_t set, uint32_t
    descriptorWriteCount, const VkWriteDescriptorSet* pDescriptorWrites)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSetKHR(commandBuffer,
	    pipelineBindPoint, layout, set, descriptorWriteCount,
	    pDescriptorWrites);
}

SHOWN void VKAPI_CALL
vkCmdPushDescriptorSetWithTemplate(VkCommandBuffer commandBuffer,
    VkDescriptorUpdateTemplate descriptorUpdateTemplate, VkPipelineLayout
    layout, uint32_t set, const void* pData)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSetWithTemplate(commandBuffer,
	    descriptorUpdateTemplate, layout, set, pData);
}

SHOWN void VKAPI_CALL
vkCmdPushDescriptorSetWithTemplate2(VkCommandBuffer commandBuffer, const
    VkPushDescriptorSetWithTemplateInfo* pPushDescriptorSetWithTemplateInfo)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSetWithTemplate2(commandBuffer,
	    pPushDescriptorSetWithTemplateInfo);
}

void VKAPI_CALL
vkCmdPushDescriptorSetWithTemplate2KHR(VkCommandBuffer commandBuffer, const
    VkPushDescriptorSetWithTemplateInfo* pPushDescriptorSetWithTemplateInfo)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSetWithTemplate2KHR(commandBuffer,
	    pPushDescriptorSetWithTemplateInfo);
}

void VKAPI_CALL
vkCmdPushDescriptorSetWithTemplateKHR(VkCommandBuffer commandBuffer,
    VkDescriptorUpdateTemplate descriptorUpdateTemplate, VkPipelineLayout
    layout, uint32_t set, const void* pData)
{
	DEVICE(commandBuffer)->CmdPushDescriptorSetWithTemplateKHR(commandBuffer,
	    descriptorUpdateTemplate, layout, set, pData);
}

SHOWN void VKAPI_CALL
vkCmdResetEvent(VkCommandBuffer commandBuffer, VkEvent event,
    VkPipelineStageFlags stageMask)
{
	DEVICE(commandBuffer)->CmdResetEvent(commandBuffer, event, stageMask);
}

SHOWN void VKAPI_CALL
vkCmdResetEvent2(VkCommandBuffer commandBuffer, VkEvent event,
    VkPipelineStageFlags2 stageMask)
{
	DEVICE(commandBuffer)->CmdResetEvent2(commandBuffer, event, stageMask);
}

void VKAPI_CALL
vkCmdResetEvent2KHR(VkCommandBuffer commandBuffer, VkEvent event,
    VkPipelineStageFlags2 stageMask)
{
	DEVICE(commandBuffer)->CmdResetEvent2KHR(commandBuffer, event,
	    stageMask);
}

SHOWN void VKAPI_CALL
vkCmdResetQueryPool(VkCommandBuffer commandBuffer, VkQueryPool queryPool,
    uint32_t firstQuery, uint32_t queryCount)
{
	DEVICE(commandBuffer)->CmdResetQueryPool(commandBuffer, queryPool, firstQuery,
	    queryCount);
}

SHOWN void VKAPI_CALL
vkCmdResolveImage(VkCommandBuffer commandBuffer, VkImage srcImage,
    VkImageLayout srcImageLayout, VkImage dstImage, VkImageLayout
    dstImageLayout, uint32_t regionCount, const VkImageResolve* pRegions)
{
	DEVICE(commandBuffer)->CmdResolveImage(commandBuffer, srcImage,
	    srcImageLayout, dstImage, dstImageLayout, regionCount, pRegions);
}

SHOWN void VKAPI_CALL
vkCmdResolveImage2(VkCommandBuffer commandBuffer, const VkResolveImageInfo2*
    pResolveImageInfo)
{
	DEVICE(commandBuffer)->CmdResolveImage2(commandBuffer,
	    pResolveImageInfo);
}

void VKAPI_CALL
vkCmdResolveImage2KHR(VkCommandBuffer commandBuffer, const VkResolveImageInfo2*
    pResolveImageInfo)
{
	DEVICE(commandBuffer)->CmdResolveImage2KHR(commandBuffer,
	    pResolveImageInfo);
}

void VKAPI_CALL
vkCmdSetAlphaToCoverageEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    alphaToCoverageEnable)
{
	DEVICE(commandBuffer)->CmdSetAlphaToCoverageEnableEXT(commandBuffer,
	    alphaToCoverageEnable);
}

void VKAPI_CALL
vkCmdSetAlphaToOneEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    alphaToOneEnable)
{
	DEVICE(commandBuffer)->CmdSetAlphaToOneEnableEXT(commandBuffer,
	    alphaToOneEnable);
}

void VKAPI_CALL
vkCmdSetAttachmentFeedbackLoopEnableEXT(VkCommandBuffer commandBuffer,
    VkImageAspectFlags aspectMask)
{
	DEVICE(commandBuffer)->CmdSetAttachmentFeedbackLoopEnableEXT(commandBuffer,
	    aspectMask);
}

SHOWN void VKAPI_CALL
vkCmdSetBlendConstants(VkCommandBuffer commandBuffer, const float
    blendConstants[4])
{
	DEVICE(commandBuffer)->CmdSetBlendConstants(commandBuffer,
	    blendConstants);
}

void VKAPI_CALL
vkCmdSetCheckpointNV(VkCommandBuffer commandBuffer, const void*
    pCheckpointMarker)
{
	DEVICE(commandBuffer)->CmdSetCheckpointNV(commandBuffer,
	    pCheckpointMarker);
}

void VKAPI_CALL
vkCmdSetCoarseSampleOrderNV(VkCommandBuffer commandBuffer,
    VkCoarseSampleOrderTypeNV sampleOrderType, uint32_t customSampleOrderCount,
    const VkCoarseSampleOrderCustomNV* pCustomSampleOrders)
{
	DEVICE(commandBuffer)->CmdSetCoarseSampleOrderNV(commandBuffer,
	    sampleOrderType, customSampleOrderCount, pCustomSampleOrders);
}

void VKAPI_CALL
vkCmdSetColorBlendAdvancedEXT(VkCommandBuffer commandBuffer, uint32_t
    firstAttachment, uint32_t attachmentCount, const VkColorBlendAdvancedEXT*
    pColorBlendAdvanced)
{
	DEVICE(commandBuffer)->CmdSetColorBlendAdvancedEXT(commandBuffer,
	    firstAttachment, attachmentCount, pColorBlendAdvanced);
}

void VKAPI_CALL
vkCmdSetColorBlendEnableEXT(VkCommandBuffer commandBuffer, uint32_t
    firstAttachment, uint32_t attachmentCount, const VkBool32*
    pColorBlendEnables)
{
	DEVICE(commandBuffer)->CmdSetColorBlendEnableEXT(commandBuffer,
	    firstAttachment, attachmentCount, pColorBlendEnables);
}

void VKAPI_CALL
vkCmdSetColorBlendEquationEXT(VkCommandBuffer commandBuffer, uint32_t
    firstAttachment, uint32_t attachmentCount, const VkColorBlendEquationEXT*
    pColorBlendEquations)
{
	DEVICE(commandBuffer)->CmdSetColorBlendEquationEXT(commandBuffer,
	    firstAttachment, attachmentCount, pColorBlendEquations);
}

void VKAPI_CALL
vkCmdSetColorWriteEnableEXT(VkCommandBuffer commandBuffer, uint32_t
    attachmentCount, const VkBool32* pColorWriteEnables)
{
	DEVICE(commandBuffer)->CmdSetColorWriteEnableEXT(commandBuffer,
	    attachmentCount, pColorWriteEnables);
}

void VKAPI_CALL
vkCmdSetColorWriteMaskEXT(VkCommandBuffer commandBuffer, uint32_t
    firstAttachment, uint32_t attachmentCount, const VkColorComponentFlags*
    pColorWriteMasks)
{
	DEVICE(commandBuffer)->CmdSetColorWriteMaskEXT(commandBuffer, firstAttachment,
	    attachmentCount, pColorWriteMasks);
}

void VKAPI_CALL
vkCmdSetComputeOccupancyPriorityNV(VkCommandBuffer commandBuffer, const
    VkComputeOccupancyPriorityParametersNV* pParameters)
{
	DEVICE(commandBuffer)->CmdSetComputeOccupancyPriorityNV(commandBuffer,
	    pParameters);
}

void VKAPI_CALL
vkCmdSetConservativeRasterizationModeEXT(VkCommandBuffer commandBuffer,
    VkConservativeRasterizationModeEXT conservativeRasterizationMode)
{
	DEVICE(commandBuffer)->CmdSetConservativeRasterizationModeEXT(commandBuffer,
	    conservativeRasterizationMode);
}

void VKAPI_CALL
vkCmdSetCoverageModulationModeNV(VkCommandBuffer commandBuffer,
    VkCoverageModulationModeNV coverageModulationMode)
{
	DEVICE(commandBuffer)->CmdSetCoverageModulationModeNV(commandBuffer,
	    coverageModulationMode);
}

void VKAPI_CALL
vkCmdSetCoverageModulationTableEnableNV(VkCommandBuffer commandBuffer, VkBool32
    coverageModulationTableEnable)
{
	DEVICE(commandBuffer)->CmdSetCoverageModulationTableEnableNV(commandBuffer,
	    coverageModulationTableEnable);
}

void VKAPI_CALL
vkCmdSetCoverageModulationTableNV(VkCommandBuffer commandBuffer, uint32_t
    coverageModulationTableCount, const float* pCoverageModulationTable)
{
	DEVICE(commandBuffer)->CmdSetCoverageModulationTableNV(commandBuffer,
	    coverageModulationTableCount, pCoverageModulationTable);
}

void VKAPI_CALL
vkCmdSetCoverageReductionModeNV(VkCommandBuffer commandBuffer,
    VkCoverageReductionModeNV coverageReductionMode)
{
	DEVICE(commandBuffer)->CmdSetCoverageReductionModeNV(commandBuffer,
	    coverageReductionMode);
}

void VKAPI_CALL
vkCmdSetCoverageToColorEnableNV(VkCommandBuffer commandBuffer, VkBool32
    coverageToColorEnable)
{
	DEVICE(commandBuffer)->CmdSetCoverageToColorEnableNV(commandBuffer,
	    coverageToColorEnable);
}

void VKAPI_CALL
vkCmdSetCoverageToColorLocationNV(VkCommandBuffer commandBuffer, uint32_t
    coverageToColorLocation)
{
	DEVICE(commandBuffer)->CmdSetCoverageToColorLocationNV(commandBuffer,
	    coverageToColorLocation);
}

SHOWN void VKAPI_CALL
vkCmdSetCullMode(VkCommandBuffer commandBuffer, VkCullModeFlags cullMode)
{
	DEVICE(commandBuffer)->CmdSetCullMode(commandBuffer, cullMode);
}

void VKAPI_CALL
vkCmdSetCullModeEXT(VkCommandBuffer commandBuffer, VkCullModeFlags cullMode)
{
	DEVICE(commandBuffer)->CmdSetCullModeEXT(commandBuffer, cullMode);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthBias(VkCommandBuffer commandBuffer, float depthBiasConstantFactor,
    float depthBiasClamp, float depthBiasSlopeFactor)
{
	DEVICE(commandBuffer)->CmdSetDepthBias(commandBuffer, depthBiasConstantFactor,
	    depthBiasClamp, depthBiasSlopeFactor);
}

void VKAPI_CALL
vkCmdSetDepthBias2EXT(VkCommandBuffer commandBuffer, const VkDepthBiasInfoEXT*
    pDepthBiasInfo)
{
	DEVICE(commandBuffer)->CmdSetDepthBias2EXT(commandBuffer,
	    pDepthBiasInfo);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthBiasEnable(VkCommandBuffer commandBuffer, VkBool32 depthBiasEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthBiasEnable(commandBuffer,
	    depthBiasEnable);
}

void VKAPI_CALL
vkCmdSetDepthBiasEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    depthBiasEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthBiasEnableEXT(commandBuffer,
	    depthBiasEnable);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthBounds(VkCommandBuffer commandBuffer, float minDepthBounds, float
    maxDepthBounds)
{
	DEVICE(commandBuffer)->CmdSetDepthBounds(commandBuffer, minDepthBounds,
	    maxDepthBounds);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthBoundsTestEnable(VkCommandBuffer commandBuffer, VkBool32
    depthBoundsTestEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthBoundsTestEnable(commandBuffer,
	    depthBoundsTestEnable);
}

void VKAPI_CALL
vkCmdSetDepthBoundsTestEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    depthBoundsTestEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthBoundsTestEnableEXT(commandBuffer,
	    depthBoundsTestEnable);
}

void VKAPI_CALL
vkCmdSetDepthClampEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    depthClampEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthClampEnableEXT(commandBuffer,
	    depthClampEnable);
}

void VKAPI_CALL
vkCmdSetDepthClampRangeEXT(VkCommandBuffer commandBuffer, VkDepthClampModeEXT
    depthClampMode, const VkDepthClampRangeEXT* pDepthClampRange)
{
	DEVICE(commandBuffer)->CmdSetDepthClampRangeEXT(commandBuffer, depthClampMode,
	    pDepthClampRange);
}

void VKAPI_CALL
vkCmdSetDepthClipEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    depthClipEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthClipEnableEXT(commandBuffer,
	    depthClipEnable);
}

void VKAPI_CALL
vkCmdSetDepthClipNegativeOneToOneEXT(VkCommandBuffer commandBuffer, VkBool32
    negativeOneToOne)
{
	DEVICE(commandBuffer)->CmdSetDepthClipNegativeOneToOneEXT(commandBuffer,
	    negativeOneToOne);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthCompareOp(VkCommandBuffer commandBuffer, VkCompareOp
    depthCompareOp)
{
	DEVICE(commandBuffer)->CmdSetDepthCompareOp(commandBuffer,
	    depthCompareOp);
}

void VKAPI_CALL
vkCmdSetDepthCompareOpEXT(VkCommandBuffer commandBuffer, VkCompareOp
    depthCompareOp)
{
	DEVICE(commandBuffer)->CmdSetDepthCompareOpEXT(commandBuffer,
	    depthCompareOp);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthTestEnable(VkCommandBuffer commandBuffer, VkBool32 depthTestEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthTestEnable(commandBuffer,
	    depthTestEnable);
}

void VKAPI_CALL
vkCmdSetDepthTestEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    depthTestEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthTestEnableEXT(commandBuffer,
	    depthTestEnable);
}

SHOWN void VKAPI_CALL
vkCmdSetDepthWriteEnable(VkCommandBuffer commandBuffer, VkBool32
    depthWriteEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthWriteEnable(commandBuffer,
	    depthWriteEnable);
}

void VKAPI_CALL
vkCmdSetDepthWriteEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    depthWriteEnable)
{
	DEVICE(commandBuffer)->CmdSetDepthWriteEnableEXT(commandBuffer,
	    depthWriteEnable);
}

void VKAPI_CALL
vkCmdSetDescriptorBufferOffsets2EXT(VkCommandBuffer commandBuffer, const
    VkSetDescriptorBufferOffsetsInfoEXT* pSetDescriptorBufferOffsetsInfo)
{
	DEVICE(commandBuffer)->CmdSetDescriptorBufferOffsets2EXT(commandBuffer,
	    pSetDescriptorBufferOffsetsInfo);
}

void VKAPI_CALL
vkCmdSetDescriptorBufferOffsetsEXT(VkCommandBuffer commandBuffer,
    VkPipelineBindPoint pipelineBindPoint, VkPipelineLayout layout, uint32_t
    firstSet, uint32_t setCount, const uint32_t* pBufferIndices, const
    VkDeviceSize* pOffsets)
{
	DEVICE(commandBuffer)->CmdSetDescriptorBufferOffsetsEXT(commandBuffer,
	    pipelineBindPoint, layout, firstSet, setCount, pBufferIndices,
	    pOffsets);
}

SHOWN void VKAPI_CALL
vkCmdSetDeviceMask(VkCommandBuffer commandBuffer, uint32_t deviceMask)
{
	DEVICE(commandBuffer)->CmdSetDeviceMask(commandBuffer, deviceMask);
}

void VKAPI_CALL
vkCmdSetDeviceMaskKHR(VkCommandBuffer commandBuffer, uint32_t deviceMask)
{
	DEVICE(commandBuffer)->CmdSetDeviceMaskKHR(commandBuffer, deviceMask);
}

void VKAPI_CALL
vkCmdSetDiscardRectangleEXT(VkCommandBuffer commandBuffer, uint32_t
    firstDiscardRectangle, uint32_t discardRectangleCount, const VkRect2D*
    pDiscardRectangles)
{
	DEVICE(commandBuffer)->CmdSetDiscardRectangleEXT(commandBuffer,
	    firstDiscardRectangle, discardRectangleCount, pDiscardRectangles);
}

void VKAPI_CALL
vkCmdSetDiscardRectangleEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    discardRectangleEnable)
{
	DEVICE(commandBuffer)->CmdSetDiscardRectangleEnableEXT(commandBuffer,
	    discardRectangleEnable);
}

void VKAPI_CALL
vkCmdSetDiscardRectangleModeEXT(VkCommandBuffer commandBuffer,
    VkDiscardRectangleModeEXT discardRectangleMode)
{
	DEVICE(commandBuffer)->CmdSetDiscardRectangleModeEXT(commandBuffer,
	    discardRectangleMode);
}

void VKAPI_CALL
vkCmdSetDispatchParametersARM(VkCommandBuffer commandBuffer, const
    VkDispatchParametersARM* pDispatchParameters)
{
	DEVICE(commandBuffer)->CmdSetDispatchParametersARM(commandBuffer,
	    pDispatchParameters);
}

SHOWN void VKAPI_CALL
vkCmdSetEvent(VkCommandBuffer commandBuffer, VkEvent event,
    VkPipelineStageFlags stageMask)
{
	DEVICE(commandBuffer)->CmdSetEvent(commandBuffer, event, stageMask);
}

SHOWN void VKAPI_CALL
vkCmdSetEvent2(VkCommandBuffer commandBuffer, VkEvent event, const
    VkDependencyInfo* pDependencyInfo)
{
	DEVICE(commandBuffer)->CmdSetEvent2(commandBuffer, event,
	    pDependencyInfo);
}

void VKAPI_CALL
vkCmdSetEvent2KHR(VkCommandBuffer commandBuffer, VkEvent event, const
    VkDependencyInfo* pDependencyInfo)
{
	DEVICE(commandBuffer)->CmdSetEvent2KHR(commandBuffer, event,
	    pDependencyInfo);
}

void VKAPI_CALL
vkCmdSetExclusiveScissorEnableNV(VkCommandBuffer commandBuffer, uint32_t
    firstExclusiveScissor, uint32_t exclusiveScissorCount, const VkBool32*
    pExclusiveScissorEnables)
{
	DEVICE(commandBuffer)->CmdSetExclusiveScissorEnableNV(commandBuffer,
	    firstExclusiveScissor, exclusiveScissorCount,
	    pExclusiveScissorEnables);
}

void VKAPI_CALL
vkCmdSetExclusiveScissorNV(VkCommandBuffer commandBuffer, uint32_t
    firstExclusiveScissor, uint32_t exclusiveScissorCount, const VkRect2D*
    pExclusiveScissors)
{
	DEVICE(commandBuffer)->CmdSetExclusiveScissorNV(commandBuffer,
	    firstExclusiveScissor, exclusiveScissorCount, pExclusiveScissors);
}

void VKAPI_CALL
vkCmdSetExtraPrimitiveOverestimationSizeEXT(VkCommandBuffer commandBuffer,
    float extraPrimitiveOverestimationSize)
{
	DEVICE(commandBuffer)->CmdSetExtraPrimitiveOverestimationSizeEXT(commandBuffer, extraPrimitiveOverestimationSize);
}

void VKAPI_CALL
vkCmdSetFragmentShadingRateEnumNV(VkCommandBuffer commandBuffer,
    VkFragmentShadingRateNV shadingRate, const
    VkFragmentShadingRateCombinerOpKHR combinerOps[2])
{
	DEVICE(commandBuffer)->CmdSetFragmentShadingRateEnumNV(commandBuffer,
	    shadingRate, combinerOps);
}

void VKAPI_CALL
vkCmdSetFragmentShadingRateKHR(VkCommandBuffer commandBuffer, const VkExtent2D*
    pFragmentSize, const VkFragmentShadingRateCombinerOpKHR combinerOps[2])
{
	DEVICE(commandBuffer)->CmdSetFragmentShadingRateKHR(commandBuffer,
	    pFragmentSize, combinerOps);
}

SHOWN void VKAPI_CALL
vkCmdSetFrontFace(VkCommandBuffer commandBuffer, VkFrontFace frontFace)
{
	DEVICE(commandBuffer)->CmdSetFrontFace(commandBuffer, frontFace);
}

void VKAPI_CALL
vkCmdSetFrontFaceEXT(VkCommandBuffer commandBuffer, VkFrontFace frontFace)
{
	DEVICE(commandBuffer)->CmdSetFrontFaceEXT(commandBuffer, frontFace);
}

void VKAPI_CALL
vkCmdSetLineRasterizationModeEXT(VkCommandBuffer commandBuffer,
    VkLineRasterizationModeEXT lineRasterizationMode)
{
	DEVICE(commandBuffer)->CmdSetLineRasterizationModeEXT(commandBuffer,
	    lineRasterizationMode);
}

SHOWN void VKAPI_CALL
vkCmdSetLineStipple(VkCommandBuffer commandBuffer, uint32_t lineStippleFactor,
    uint16_t lineStipplePattern)
{
	DEVICE(commandBuffer)->CmdSetLineStipple(commandBuffer, lineStippleFactor,
	    lineStipplePattern);
}

void VKAPI_CALL
vkCmdSetLineStippleEXT(VkCommandBuffer commandBuffer, uint32_t
    lineStippleFactor, uint16_t lineStipplePattern)
{
	DEVICE(commandBuffer)->CmdSetLineStippleEXT(commandBuffer, lineStippleFactor,
	    lineStipplePattern);
}

void VKAPI_CALL
vkCmdSetLineStippleEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    stippledLineEnable)
{
	DEVICE(commandBuffer)->CmdSetLineStippleEnableEXT(commandBuffer,
	    stippledLineEnable);
}

void VKAPI_CALL
vkCmdSetLineStippleKHR(VkCommandBuffer commandBuffer, uint32_t
    lineStippleFactor, uint16_t lineStipplePattern)
{
	DEVICE(commandBuffer)->CmdSetLineStippleKHR(commandBuffer, lineStippleFactor,
	    lineStipplePattern);
}

SHOWN void VKAPI_CALL
vkCmdSetLineWidth(VkCommandBuffer commandBuffer, float lineWidth)
{
	DEVICE(commandBuffer)->CmdSetLineWidth(commandBuffer, lineWidth);
}

void VKAPI_CALL
vkCmdSetLogicOpEXT(VkCommandBuffer commandBuffer, VkLogicOp logicOp)
{
	DEVICE(commandBuffer)->CmdSetLogicOpEXT(commandBuffer, logicOp);
}

void VKAPI_CALL
vkCmdSetLogicOpEnableEXT(VkCommandBuffer commandBuffer, VkBool32 logicOpEnable)
{
	DEVICE(commandBuffer)->CmdSetLogicOpEnableEXT(commandBuffer,
	    logicOpEnable);
}

void VKAPI_CALL
vkCmdSetPatchControlPointsEXT(VkCommandBuffer commandBuffer, uint32_t
    patchControlPoints)
{
	DEVICE(commandBuffer)->CmdSetPatchControlPointsEXT(commandBuffer,
	    patchControlPoints);
}

VkResult VKAPI_CALL
vkCmdSetPerformanceMarkerINTEL(VkCommandBuffer commandBuffer, const
    VkPerformanceMarkerInfoINTEL* pMarkerInfo)
{
	return DEVICE(commandBuffer)->CmdSetPerformanceMarkerINTEL(commandBuffer,
	    pMarkerInfo);
}

VkResult VKAPI_CALL
vkCmdSetPerformanceOverrideINTEL(VkCommandBuffer commandBuffer, const
    VkPerformanceOverrideInfoINTEL* pOverrideInfo)
{
	return DEVICE(commandBuffer)->CmdSetPerformanceOverrideINTEL(commandBuffer,
	    pOverrideInfo);
}

VkResult VKAPI_CALL
vkCmdSetPerformanceStreamMarkerINTEL(VkCommandBuffer commandBuffer, const
    VkPerformanceStreamMarkerInfoINTEL* pMarkerInfo)
{
	return DEVICE(commandBuffer)->CmdSetPerformanceStreamMarkerINTEL(commandBuffer, pMarkerInfo);
}

void VKAPI_CALL
vkCmdSetPolygonModeEXT(VkCommandBuffer commandBuffer, VkPolygonMode polygonMode)
{
	DEVICE(commandBuffer)->CmdSetPolygonModeEXT(commandBuffer, polygonMode);
}

SHOWN void VKAPI_CALL
vkCmdSetPrimitiveRestartEnable(VkCommandBuffer commandBuffer, VkBool32
    primitiveRestartEnable)
{
	DEVICE(commandBuffer)->CmdSetPrimitiveRestartEnable(commandBuffer,
	    primitiveRestartEnable);
}

void VKAPI_CALL
vkCmdSetPrimitiveRestartEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    primitiveRestartEnable)
{
	DEVICE(commandBuffer)->CmdSetPrimitiveRestartEnableEXT(commandBuffer,
	    primitiveRestartEnable);
}

void VKAPI_CALL
vkCmdSetPrimitiveRestartIndexEXT(VkCommandBuffer commandBuffer, uint32_t
    primitiveRestartIndex)
{
	DEVICE(commandBuffer)->CmdSetPrimitiveRestartIndexEXT(commandBuffer,
	    primitiveRestartIndex);
}

SHOWN void VKAPI_CALL
vkCmdSetPrimitiveTopology(VkCommandBuffer commandBuffer, VkPrimitiveTopology
    primitiveTopology)
{
	DEVICE(commandBuffer)->CmdSetPrimitiveTopology(commandBuffer,
	    primitiveTopology);
}

void VKAPI_CALL
vkCmdSetPrimitiveTopologyEXT(VkCommandBuffer commandBuffer, VkPrimitiveTopology
    primitiveTopology)
{
	DEVICE(commandBuffer)->CmdSetPrimitiveTopologyEXT(commandBuffer,
	    primitiveTopology);
}

void VKAPI_CALL
vkCmdSetProvokingVertexModeEXT(VkCommandBuffer commandBuffer,
    VkProvokingVertexModeEXT provokingVertexMode)
{
	DEVICE(commandBuffer)->CmdSetProvokingVertexModeEXT(commandBuffer,
	    provokingVertexMode);
}

void VKAPI_CALL
vkCmdSetRasterizationSamplesEXT(VkCommandBuffer commandBuffer,
    VkSampleCountFlagBits rasterizationSamples)
{
	DEVICE(commandBuffer)->CmdSetRasterizationSamplesEXT(commandBuffer,
	    rasterizationSamples);
}

void VKAPI_CALL
vkCmdSetRasterizationStreamEXT(VkCommandBuffer commandBuffer, uint32_t
    rasterizationStream)
{
	DEVICE(commandBuffer)->CmdSetRasterizationStreamEXT(commandBuffer,
	    rasterizationStream);
}

SHOWN void VKAPI_CALL
vkCmdSetRasterizerDiscardEnable(VkCommandBuffer commandBuffer, VkBool32
    rasterizerDiscardEnable)
{
	DEVICE(commandBuffer)->CmdSetRasterizerDiscardEnable(commandBuffer,
	    rasterizerDiscardEnable);
}

void VKAPI_CALL
vkCmdSetRasterizerDiscardEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    rasterizerDiscardEnable)
{
	DEVICE(commandBuffer)->CmdSetRasterizerDiscardEnableEXT(commandBuffer,
	    rasterizerDiscardEnable);
}

void VKAPI_CALL
vkCmdSetRayTracingPipelineStackSizeKHR(VkCommandBuffer commandBuffer, uint32_t
    pipelineStackSize)
{
	DEVICE(commandBuffer)->CmdSetRayTracingPipelineStackSizeKHR(commandBuffer,
	    pipelineStackSize);
}

SHOWN void VKAPI_CALL
vkCmdSetRenderingAttachmentLocations(VkCommandBuffer commandBuffer, const
    VkRenderingAttachmentLocationInfo* pLocationInfo)
{
	DEVICE(commandBuffer)->CmdSetRenderingAttachmentLocations(commandBuffer,
	    pLocationInfo);
}

void VKAPI_CALL
vkCmdSetRenderingAttachmentLocationsKHR(VkCommandBuffer commandBuffer, const
    VkRenderingAttachmentLocationInfo* pLocationInfo)
{
	DEVICE(commandBuffer)->CmdSetRenderingAttachmentLocationsKHR(commandBuffer,
	    pLocationInfo);
}

SHOWN void VKAPI_CALL
vkCmdSetRenderingInputAttachmentIndices(VkCommandBuffer commandBuffer, const
    VkRenderingInputAttachmentIndexInfo* pInputAttachmentIndexInfo)
{
	DEVICE(commandBuffer)->CmdSetRenderingInputAttachmentIndices(commandBuffer,
	    pInputAttachmentIndexInfo);
}

void VKAPI_CALL
vkCmdSetRenderingInputAttachmentIndicesKHR(VkCommandBuffer commandBuffer, const
    VkRenderingInputAttachmentIndexInfo* pInputAttachmentIndexInfo)
{
	DEVICE(commandBuffer)->CmdSetRenderingInputAttachmentIndicesKHR(commandBuffer,
	    pInputAttachmentIndexInfo);
}

void VKAPI_CALL
vkCmdSetRepresentativeFragmentTestEnableNV(VkCommandBuffer commandBuffer,
    VkBool32 representativeFragmentTestEnable)
{
	DEVICE(commandBuffer)->CmdSetRepresentativeFragmentTestEnableNV(commandBuffer,
	    representativeFragmentTestEnable);
}

void VKAPI_CALL
vkCmdSetSampleLocationsEXT(VkCommandBuffer commandBuffer, const
    VkSampleLocationsInfoEXT* pSampleLocationsInfo)
{
	DEVICE(commandBuffer)->CmdSetSampleLocationsEXT(commandBuffer,
	    pSampleLocationsInfo);
}

void VKAPI_CALL
vkCmdSetSampleLocationsEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    sampleLocationsEnable)
{
	DEVICE(commandBuffer)->CmdSetSampleLocationsEnableEXT(commandBuffer,
	    sampleLocationsEnable);
}

void VKAPI_CALL
vkCmdSetSampleMaskEXT(VkCommandBuffer commandBuffer, VkSampleCountFlagBits
    samples, const VkSampleMask* pSampleMask)
{
	DEVICE(commandBuffer)->CmdSetSampleMaskEXT(commandBuffer, samples,
	    pSampleMask);
}

SHOWN void VKAPI_CALL
vkCmdSetScissor(VkCommandBuffer commandBuffer, uint32_t firstScissor, uint32_t
    scissorCount, const VkRect2D* pScissors)
{
	DEVICE(commandBuffer)->CmdSetScissor(commandBuffer, firstScissor,
	    scissorCount, pScissors);
}

SHOWN void VKAPI_CALL
vkCmdSetScissorWithCount(VkCommandBuffer commandBuffer, uint32_t scissorCount,
    const VkRect2D* pScissors)
{
	DEVICE(commandBuffer)->CmdSetScissorWithCount(commandBuffer, scissorCount,
	    pScissors);
}

void VKAPI_CALL
vkCmdSetScissorWithCountEXT(VkCommandBuffer commandBuffer, uint32_t
    scissorCount, const VkRect2D* pScissors)
{
	DEVICE(commandBuffer)->CmdSetScissorWithCountEXT(commandBuffer, scissorCount,
	    pScissors);
}

void VKAPI_CALL
vkCmdSetShadingRateImageEnableNV(VkCommandBuffer commandBuffer, VkBool32
    shadingRateImageEnable)
{
	DEVICE(commandBuffer)->CmdSetShadingRateImageEnableNV(commandBuffer,
	    shadingRateImageEnable);
}

SHOWN void VKAPI_CALL
vkCmdSetStencilCompareMask(VkCommandBuffer commandBuffer, VkStencilFaceFlags
    faceMask, uint32_t compareMask)
{
	DEVICE(commandBuffer)->CmdSetStencilCompareMask(commandBuffer, faceMask,
	    compareMask);
}

SHOWN void VKAPI_CALL
vkCmdSetStencilOp(VkCommandBuffer commandBuffer, VkStencilFaceFlags faceMask,
    VkStencilOp failOp, VkStencilOp passOp, VkStencilOp depthFailOp,
    VkCompareOp compareOp)
{
	DEVICE(commandBuffer)->CmdSetStencilOp(commandBuffer, faceMask, failOp,
	    passOp, depthFailOp, compareOp);
}

void VKAPI_CALL
vkCmdSetStencilOpEXT(VkCommandBuffer commandBuffer, VkStencilFaceFlags
    faceMask, VkStencilOp failOp, VkStencilOp passOp, VkStencilOp depthFailOp,
    VkCompareOp compareOp)
{
	DEVICE(commandBuffer)->CmdSetStencilOpEXT(commandBuffer, faceMask, failOp,
	    passOp, depthFailOp, compareOp);
}

SHOWN void VKAPI_CALL
vkCmdSetStencilReference(VkCommandBuffer commandBuffer, VkStencilFaceFlags
    faceMask, uint32_t reference)
{
	DEVICE(commandBuffer)->CmdSetStencilReference(commandBuffer, faceMask,
	    reference);
}

SHOWN void VKAPI_CALL
vkCmdSetStencilTestEnable(VkCommandBuffer commandBuffer, VkBool32
    stencilTestEnable)
{
	DEVICE(commandBuffer)->CmdSetStencilTestEnable(commandBuffer,
	    stencilTestEnable);
}

void VKAPI_CALL
vkCmdSetStencilTestEnableEXT(VkCommandBuffer commandBuffer, VkBool32
    stencilTestEnable)
{
	DEVICE(commandBuffer)->CmdSetStencilTestEnableEXT(commandBuffer,
	    stencilTestEnable);
}

SHOWN void VKAPI_CALL
vkCmdSetStencilWriteMask(VkCommandBuffer commandBuffer, VkStencilFaceFlags
    faceMask, uint32_t writeMask)
{
	DEVICE(commandBuffer)->CmdSetStencilWriteMask(commandBuffer, faceMask,
	    writeMask);
}

void VKAPI_CALL
vkCmdSetTessellationDomainOriginEXT(VkCommandBuffer commandBuffer,
    VkTessellationDomainOrigin domainOrigin)
{
	DEVICE(commandBuffer)->CmdSetTessellationDomainOriginEXT(commandBuffer,
	    domainOrigin);
}

void VKAPI_CALL
vkCmdSetVertexInputEXT(VkCommandBuffer commandBuffer, uint32_t
    vertexBindingDescriptionCount, const VkVertexInputBindingDescription2EXT*
    pVertexBindingDescriptions, uint32_t vertexAttributeDescriptionCount, const
    VkVertexInputAttributeDescription2EXT* pVertexAttributeDescriptions)
{
	DEVICE(commandBuffer)->CmdSetVertexInputEXT(commandBuffer,
	    vertexBindingDescriptionCount, pVertexBindingDescriptions,
	    vertexAttributeDescriptionCount, pVertexAttributeDescriptions);
}

SHOWN void VKAPI_CALL
vkCmdSetViewport(VkCommandBuffer commandBuffer, uint32_t firstViewport,
    uint32_t viewportCount, const VkViewport* pViewports)
{
	DEVICE(commandBuffer)->CmdSetViewport(commandBuffer, firstViewport,
	    viewportCount, pViewports);
}

void VKAPI_CALL
vkCmdSetViewportShadingRatePaletteNV(VkCommandBuffer commandBuffer, uint32_t
    firstViewport, uint32_t viewportCount, const VkShadingRatePaletteNV*
    pShadingRatePalettes)
{
	DEVICE(commandBuffer)->CmdSetViewportShadingRatePaletteNV(commandBuffer,
	    firstViewport, viewportCount, pShadingRatePalettes);
}

void VKAPI_CALL
vkCmdSetViewportSwizzleNV(VkCommandBuffer commandBuffer, uint32_t
    firstViewport, uint32_t viewportCount, const VkViewportSwizzleNV*
    pViewportSwizzles)
{
	DEVICE(commandBuffer)->CmdSetViewportSwizzleNV(commandBuffer, firstViewport,
	    viewportCount, pViewportSwizzles);
}

void VKAPI_CALL
vkCmdSetViewportWScalingEnableNV(VkCommandBuffer commandBuffer, VkBool32
    viewportWScalingEnable)
{
	DEVICE(commandBuffer)->CmdSetViewportWScalingEnableNV(commandBuffer,
	    viewportWScalingEnable);
}

void VKAPI_CALL
vkCmdSetViewportWScalingNV(VkCommandBuffer commandBuffer, uint32_t
    firstViewport, uint32_t viewportCount, const VkViewportWScalingNV*
    pViewportWScalings)
{
	DEVICE(commandBuffer)->CmdSetViewportWScalingNV(commandBuffer, firstViewport,
	    viewportCount, pViewportWScalings);
}

SHOWN void VKAPI_CALL
vkCmdSetViewportWithCount(VkCommandBuffer commandBuffer, uint32_t
    viewportCount, const VkViewport* pViewports)
{
	DEVICE(commandBuffer)->CmdSetViewportWithCount(commandBuffer, viewportCount,
	    pViewports);
}

void VKAPI_CALL
vkCmdSetViewportWithCountEXT(VkCommandBuffer commandBuffer, uint32_t
    viewportCount, const VkViewport* pViewports)
{
	DEVICE(commandBuffer)->CmdSetViewportWithCountEXT(commandBuffer,
	    viewportCount, pViewports);
}

void VKAPI_CALL
vkCmdSubpassShadingHUAWEI(VkCommandBuffer commandBuffer)
{
	DEVICE(commandBuffer)->CmdSubpassShadingHUAWEI(commandBuffer);
}

void VKAPI_CALL
vkCmdTraceRaysIndirect2KHR(VkCommandBuffer commandBuffer, VkDeviceAddress
    indirectDeviceAddress)
{
	DEVICE(commandBuffer)->CmdTraceRaysIndirect2KHR(commandBuffer,
	    indirectDeviceAddress);
}

void VKAPI_CALL
vkCmdTraceRaysIndirectKHR(VkCommandBuffer commandBuffer, const
    VkStridedDeviceAddressRegionKHR* pRaygenShaderBindingTable, const
    VkStridedDeviceAddressRegionKHR* pMissShaderBindingTable, const
    VkStridedDeviceAddressRegionKHR* pHitShaderBindingTable, const
    VkStridedDeviceAddressRegionKHR* pCallableShaderBindingTable,
    VkDeviceAddress indirectDeviceAddress)
{
	DEVICE(commandBuffer)->CmdTraceRaysIndirectKHR(commandBuffer,
	    pRaygenShaderBindingTable, pMissShaderBindingTable,
	    pHitShaderBindingTable, pCallableShaderBindingTable,
	    indirectDeviceAddress);
}

void VKAPI_CALL
vkCmdTraceRaysKHR(VkCommandBuffer commandBuffer, const
    VkStridedDeviceAddressRegionKHR* pRaygenShaderBindingTable, const
    VkStridedDeviceAddressRegionKHR* pMissShaderBindingTable, const
    VkStridedDeviceAddressRegionKHR* pHitShaderBindingTable, const
    VkStridedDeviceAddressRegionKHR* pCallableShaderBindingTable, uint32_t
    width, uint32_t height, uint32_t depth)
{
	DEVICE(commandBuffer)->CmdTraceRaysKHR(commandBuffer,
	    pRaygenShaderBindingTable, pMissShaderBindingTable,
	    pHitShaderBindingTable, pCallableShaderBindingTable, width, height,
	    depth);
}

void VKAPI_CALL
vkCmdTraceRaysNV(VkCommandBuffer commandBuffer, VkBuffer
    raygenShaderBindingTableBuffer, VkDeviceSize raygenShaderBindingOffset,
    VkBuffer missShaderBindingTableBuffer, VkDeviceSize
    missShaderBindingOffset, VkDeviceSize missShaderBindingStride, VkBuffer
    hitShaderBindingTableBuffer, VkDeviceSize hitShaderBindingOffset,
    VkDeviceSize hitShaderBindingStride, VkBuffer
    callableShaderBindingTableBuffer, VkDeviceSize callableShaderBindingOffset,
    VkDeviceSize callableShaderBindingStride, uint32_t width, uint32_t height,
    uint32_t depth)
{
	DEVICE(commandBuffer)->CmdTraceRaysNV(commandBuffer,
	    raygenShaderBindingTableBuffer, raygenShaderBindingOffset,
	    missShaderBindingTableBuffer, missShaderBindingOffset,
	    missShaderBindingStride, hitShaderBindingTableBuffer,
	    hitShaderBindingOffset, hitShaderBindingStride,
	    callableShaderBindingTableBuffer, callableShaderBindingOffset,
	    callableShaderBindingStride, width, height, depth);
}

SHOWN void VKAPI_CALL
vkCmdUpdateBuffer(VkCommandBuffer commandBuffer, VkBuffer dstBuffer,
    VkDeviceSize dstOffset, VkDeviceSize dataSize, const void* pData)
{
	DEVICE(commandBuffer)->CmdUpdateBuffer(commandBuffer, dstBuffer, dstOffset,
	    dataSize, pData);
}

void VKAPI_CALL
vkCmdUpdateMemoryKHR(VkCommandBuffer commandBuffer, const
    VkDeviceAddressRangeKHR* pDstRange, VkAddressCommandFlagsKHR dstFlags,
    VkDeviceSize dataSize, const void* pData)
{
	DEVICE(commandBuffer)->CmdUpdateMemoryKHR(commandBuffer, pDstRange, dstFlags,
	    dataSize, pData);
}

void VKAPI_CALL
vkCmdUpdatePipelineIndirectBufferNV(VkCommandBuffer commandBuffer,
    VkPipelineBindPoint pipelineBindPoint, VkPipeline pipeline)
{
	DEVICE(commandBuffer)->CmdUpdatePipelineIndirectBufferNV(commandBuffer,
	    pipelineBindPoint, pipeline);
}

SHOWN void VKAPI_CALL
vkCmdWaitEvents(VkCommandBuffer commandBuffer, uint32_t eventCount, const
    VkEvent* pEvents, VkPipelineStageFlags srcStageMask, VkPipelineStageFlags
    dstStageMask, uint32_t memoryBarrierCount, const VkMemoryBarrier*
    pMemoryBarriers, uint32_t bufferMemoryBarrierCount, const
    VkBufferMemoryBarrier* pBufferMemoryBarriers, uint32_t
    imageMemoryBarrierCount, const VkImageMemoryBarrier* pImageMemoryBarriers)
{
	DEVICE(commandBuffer)->CmdWaitEvents(commandBuffer, eventCount, pEvents,
	    srcStageMask, dstStageMask, memoryBarrierCount, pMemoryBarriers,
	    bufferMemoryBarrierCount, pBufferMemoryBarriers, imageMemoryBarrierCount,
	    pImageMemoryBarriers);
}

SHOWN void VKAPI_CALL
vkCmdWaitEvents2(VkCommandBuffer commandBuffer, uint32_t eventCount, const
    VkEvent* pEvents, const VkDependencyInfo* pDependencyInfos)
{
	DEVICE(commandBuffer)->CmdWaitEvents2(commandBuffer, eventCount, pEvents,
	    pDependencyInfos);
}

void VKAPI_CALL
vkCmdWaitEvents2KHR(VkCommandBuffer commandBuffer, uint32_t eventCount, const
    VkEvent* pEvents, const VkDependencyInfo* pDependencyInfos)
{
	DEVICE(commandBuffer)->CmdWaitEvents2KHR(commandBuffer, eventCount, pEvents,
	    pDependencyInfos);
}

void VKAPI_CALL
vkCmdWriteAccelerationStructuresPropertiesKHR(VkCommandBuffer commandBuffer,
    uint32_t accelerationStructureCount, const VkAccelerationStructureKHR*
    pAccelerationStructures, VkQueryType queryType, VkQueryPool queryPool,
    uint32_t firstQuery)
{
	DEVICE(commandBuffer)->CmdWriteAccelerationStructuresPropertiesKHR(commandBuffer, accelerationStructureCount, pAccelerationStructures, queryType, queryPool, firstQuery);
}

void VKAPI_CALL
vkCmdWriteAccelerationStructuresPropertiesNV(VkCommandBuffer commandBuffer,
    uint32_t accelerationStructureCount, const VkAccelerationStructureNV*
    pAccelerationStructures, VkQueryType queryType, VkQueryPool queryPool,
    uint32_t firstQuery)
{
	DEVICE(commandBuffer)->CmdWriteAccelerationStructuresPropertiesNV(commandBuffer, accelerationStructureCount, pAccelerationStructures, queryType, queryPool, firstQuery);
}

void VKAPI_CALL
vkCmdWriteBufferMarker2AMD(VkCommandBuffer commandBuffer, VkPipelineStageFlags2
    stage, VkBuffer dstBuffer, VkDeviceSize dstOffset, uint32_t marker)
{
	DEVICE(commandBuffer)->CmdWriteBufferMarker2AMD(commandBuffer, stage,
	    dstBuffer, dstOffset, marker);
}

void VKAPI_CALL
vkCmdWriteBufferMarkerAMD(VkCommandBuffer commandBuffer,
    VkPipelineStageFlagBits pipelineStage, VkBuffer dstBuffer, VkDeviceSize
    dstOffset, uint32_t marker)
{
	DEVICE(commandBuffer)->CmdWriteBufferMarkerAMD(commandBuffer, pipelineStage,
	    dstBuffer, dstOffset, marker);
}

void VKAPI_CALL
vkCmdWriteMarkerToMemoryAMD(VkCommandBuffer commandBuffer, const
    VkMemoryMarkerInfoAMD* pInfo)
{
	DEVICE(commandBuffer)->CmdWriteMarkerToMemoryAMD(commandBuffer, pInfo);
}

void VKAPI_CALL
vkCmdWriteMicromapsPropertiesEXT(VkCommandBuffer commandBuffer, uint32_t
    micromapCount, const VkMicromapEXT* pMicromaps, VkQueryType queryType,
    VkQueryPool queryPool, uint32_t firstQuery)
{
	DEVICE(commandBuffer)->CmdWriteMicromapsPropertiesEXT(commandBuffer,
	    micromapCount, pMicromaps, queryType, queryPool, firstQuery);
}

SHOWN void VKAPI_CALL
vkCmdWriteTimestamp(VkCommandBuffer commandBuffer, VkPipelineStageFlagBits
    pipelineStage, VkQueryPool queryPool, uint32_t query)
{
	DEVICE(commandBuffer)->CmdWriteTimestamp(commandBuffer, pipelineStage,
	    queryPool, query);
}

SHOWN void VKAPI_CALL
vkCmdWriteTimestamp2(VkCommandBuffer commandBuffer, VkPipelineStageFlags2
    stage, VkQueryPool queryPool, uint32_t query)
{
	DEVICE(commandBuffer)->CmdWriteTimestamp2(commandBuffer, stage, queryPool,
	    query);
}

void VKAPI_CALL
vkCmdWriteTimestamp2KHR(VkCommandBuffer commandBuffer, VkPipelineStageFlags2
    stage, VkQueryPool queryPool, uint32_t query)
{
	DEVICE(commandBuffer)->CmdWriteTimestamp2KHR(commandBuffer, stage, queryPool,
	    query);
}

VkResult VKAPI_CALL
vkCompileDeferredNV(VkDevice device, VkPipeline pipeline, uint32_t shader)
{
	return DEVICE(device)->CompileDeferredNV(device, pipeline, shader);
}

VkResult VKAPI_CALL
vkConvertCooperativeVectorMatrixEXT(VkDevice device, const
    VkConvertCooperativeVectorMatrixInfoEXT* pInfo)
{
	return DEVICE(device)->ConvertCooperativeVectorMatrixEXT(device, pInfo);
}

VkResult VKAPI_CALL
vkConvertCooperativeVectorMatrixNV(VkDevice device, const
    VkConvertCooperativeVectorMatrixInfoEXT* pInfo)
{
	return DEVICE(device)->ConvertCooperativeVectorMatrixNV(device, pInfo);
}

VkResult VKAPI_CALL
vkCopyAccelerationStructureKHR(VkDevice device, VkDeferredOperationKHR
    deferredOperation, const VkCopyAccelerationStructureInfoKHR* pInfo)
{
	return DEVICE(device)->CopyAccelerationStructureKHR(device, deferredOperation,
	    pInfo);
}

VkResult VKAPI_CALL
vkCopyAccelerationStructureToMemoryKHR(VkDevice device, VkDeferredOperationKHR
    deferredOperation, const VkCopyAccelerationStructureToMemoryInfoKHR* pInfo)
{
	return DEVICE(device)->CopyAccelerationStructureToMemoryKHR(device,
	    deferredOperation, pInfo);
}

SHOWN VkResult VKAPI_CALL
vkCopyImageToImage(VkDevice device, const VkCopyImageToImageInfo*
    pCopyImageToImageInfo)
{
	return DEVICE(device)->CopyImageToImage(device, pCopyImageToImageInfo);
}

VkResult VKAPI_CALL
vkCopyImageToImageEXT(VkDevice device, const VkCopyImageToImageInfo*
    pCopyImageToImageInfo)
{
	return DEVICE(device)->CopyImageToImageEXT(device,
	    pCopyImageToImageInfo);
}

SHOWN VkResult VKAPI_CALL
vkCopyImageToMemory(VkDevice device, const VkCopyImageToMemoryInfo*
    pCopyImageToMemoryInfo)
{
	return DEVICE(device)->CopyImageToMemory(device,
	    pCopyImageToMemoryInfo);
}

VkResult VKAPI_CALL
vkCopyImageToMemoryEXT(VkDevice device, const VkCopyImageToMemoryInfo*
    pCopyImageToMemoryInfo)
{
	return DEVICE(device)->CopyImageToMemoryEXT(device,
	    pCopyImageToMemoryInfo);
}

VkResult VKAPI_CALL
vkCopyMemoryToAccelerationStructureKHR(VkDevice device, VkDeferredOperationKHR
    deferredOperation, const VkCopyMemoryToAccelerationStructureInfoKHR* pInfo)
{
	return DEVICE(device)->CopyMemoryToAccelerationStructureKHR(device,
	    deferredOperation, pInfo);
}

SHOWN VkResult VKAPI_CALL
vkCopyMemoryToImage(VkDevice device, const VkCopyMemoryToImageInfo*
    pCopyMemoryToImageInfo)
{
	return DEVICE(device)->CopyMemoryToImage(device,
	    pCopyMemoryToImageInfo);
}

VkResult VKAPI_CALL
vkCopyMemoryToImageEXT(VkDevice device, const VkCopyMemoryToImageInfo*
    pCopyMemoryToImageInfo)
{
	return DEVICE(device)->CopyMemoryToImageEXT(device,
	    pCopyMemoryToImageInfo);
}

VkResult VKAPI_CALL
vkCopyMemoryToMicromapEXT(VkDevice device, VkDeferredOperationKHR
    deferredOperation, const VkCopyMemoryToMicromapInfoEXT* pInfo)
{
	return DEVICE(device)->CopyMemoryToMicromapEXT(device, deferredOperation,
	    pInfo);
}

VkResult VKAPI_CALL
vkCopyMicromapEXT(VkDevice device, VkDeferredOperationKHR deferredOperation,
    const VkCopyMicromapInfoEXT* pInfo)
{
	return DEVICE(device)->CopyMicromapEXT(device, deferredOperation,
	    pInfo);
}

VkResult VKAPI_CALL
vkCopyMicromapToMemoryEXT(VkDevice device, VkDeferredOperationKHR
    deferredOperation, const VkCopyMicromapToMemoryInfoEXT* pInfo)
{
	return DEVICE(device)->CopyMicromapToMemoryEXT(device, deferredOperation,
	    pInfo);
}

VkResult VKAPI_CALL
vkCreateAccelerationStructure2KHR(VkDevice device, const
    VkAccelerationStructureCreateInfo2KHR* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkAccelerationStructureKHR*
    pAccelerationStructure)
{
	return DEVICE(device)->CreateAccelerationStructure2KHR(device, pCreateInfo,
	    pAllocator, pAccelerationStructure);
}

VkResult VKAPI_CALL
vkCreateAccelerationStructureKHR(VkDevice device, const
    VkAccelerationStructureCreateInfoKHR* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkAccelerationStructureKHR*
    pAccelerationStructure)
{
	return DEVICE(device)->CreateAccelerationStructureKHR(device, pCreateInfo,
	    pAllocator, pAccelerationStructure);
}

VkResult VKAPI_CALL
vkCreateAccelerationStructureNV(VkDevice device, const
    VkAccelerationStructureCreateInfoNV* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkAccelerationStructureNV*
    pAccelerationStructure)
{
	return DEVICE(device)->CreateAccelerationStructureNV(device, pCreateInfo,
	    pAllocator, pAccelerationStructure);
}

SHOWN VkResult VKAPI_CALL
vkCreateBuffer(VkDevice device, const VkBufferCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkBuffer* pBuffer)
{
	return DEVICE(device)->CreateBuffer(device, pCreateInfo, pAllocator,
	    pBuffer);
}

SHOWN VkResult VKAPI_CALL
vkCreateBufferView(VkDevice device, const VkBufferViewCreateInfo* pCreateInfo,
    const VkAllocationCallbacks* pAllocator, VkBufferView* pView)
{
	return DEVICE(device)->CreateBufferView(device, pCreateInfo, pAllocator,
	    pView);
}

SHOWN VkResult VKAPI_CALL
vkCreateCommandPool(VkDevice device, const VkCommandPoolCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkCommandPool*
    pCommandPool)
{
	return DEVICE(device)->CreateCommandPool(device, pCreateInfo, pAllocator,
	    pCommandPool);
}

SHOWN VkResult VKAPI_CALL
vkCreateComputePipelines(VkDevice device, VkPipelineCache pipelineCache,
    uint32_t createInfoCount, const VkComputePipelineCreateInfo* pCreateInfos,
    const VkAllocationCallbacks* pAllocator, VkPipeline* pPipelines)
{
	return DEVICE(device)->CreateComputePipelines(device, pipelineCache,
	    createInfoCount, pCreateInfos, pAllocator, pPipelines);
}

VkResult VKAPI_CALL
vkCreateCuFunctionNVX(VkDevice device, const VkCuFunctionCreateInfoNVX*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkCuFunctionNVX*
    pFunction)
{
	return DEVICE(device)->CreateCuFunctionNVX(device, pCreateInfo, pAllocator,
	    pFunction);
}

VkResult VKAPI_CALL
vkCreateCuModuleNVX(VkDevice device, const VkCuModuleCreateInfoNVX*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkCuModuleNVX*
    pModule)
{
	return DEVICE(device)->CreateCuModuleNVX(device, pCreateInfo, pAllocator,
	    pModule);
}

VkResult VKAPI_CALL
vkCreateDataGraphPipelineSessionARM(VkDevice device, const
    VkDataGraphPipelineSessionCreateInfoARM* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkDataGraphPipelineSessionARM* pSession)
{
	return DEVICE(device)->CreateDataGraphPipelineSessionARM(device, pCreateInfo,
	    pAllocator, pSession);
}

VkResult VKAPI_CALL
vkCreateDataGraphPipelinesARM(VkDevice device, VkDeferredOperationKHR
    deferredOperation, VkPipelineCache pipelineCache, uint32_t createInfoCount,
    const VkDataGraphPipelineCreateInfoARM* pCreateInfos, const
    VkAllocationCallbacks* pAllocator, VkPipeline* pPipelines)
{
	return DEVICE(device)->CreateDataGraphPipelinesARM(device, deferredOperation,
	    pipelineCache, createInfoCount, pCreateInfos, pAllocator,
	    pPipelines);
}

VkResult VKAPI_CALL
vkCreateDeferredOperationKHR(VkDevice device, const VkAllocationCallbacks*
    pAllocator, VkDeferredOperationKHR* pDeferredOperation)
{
	return DEVICE(device)->CreateDeferredOperationKHR(device, pAllocator,
	    pDeferredOperation);
}

SHOWN VkResult VKAPI_CALL
vkCreateDescriptorPool(VkDevice device, const VkDescriptorPoolCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkDescriptorPool*
    pDescriptorPool)
{
	return DEVICE(device)->CreateDescriptorPool(device, pCreateInfo, pAllocator,
	    pDescriptorPool);
}

SHOWN VkResult VKAPI_CALL
vkCreateDescriptorSetLayout(VkDevice device, const
    VkDescriptorSetLayoutCreateInfo* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkDescriptorSetLayout* pSetLayout)
{
	return DEVICE(device)->CreateDescriptorSetLayout(device, pCreateInfo,
	    pAllocator, pSetLayout);
}

SHOWN VkResult VKAPI_CALL
vkCreateDescriptorUpdateTemplate(VkDevice device, const
    VkDescriptorUpdateTemplateCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkDescriptorUpdateTemplate*
    pDescriptorUpdateTemplate)
{
	return DEVICE(device)->CreateDescriptorUpdateTemplate(device, pCreateInfo,
	    pAllocator, pDescriptorUpdateTemplate);
}

VkResult VKAPI_CALL
vkCreateDescriptorUpdateTemplateKHR(VkDevice device, const
    VkDescriptorUpdateTemplateCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkDescriptorUpdateTemplate*
    pDescriptorUpdateTemplate)
{
	return DEVICE(device)->CreateDescriptorUpdateTemplateKHR(device, pCreateInfo,
	    pAllocator, pDescriptorUpdateTemplate);
}

SHOWN VkResult VKAPI_CALL
vkCreateDisplayModeKHR(VkPhysicalDevice physicalDevice, VkDisplayKHR display,
    const VkDisplayModeCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkDisplayModeKHR* pMode)
{
	return PHYSICAL(physicalDevice)->calls->CreateDisplayModeKHR(PHYSICAL(physicalDevice)->real, display, pCreateInfo, pAllocator, pMode);
}

SHOWN VkResult VKAPI_CALL
vkCreateDisplayPlaneSurfaceKHR(VkInstance instance, const
    VkDisplaySurfaceCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface)
{
	return surface_create(instance, pCreateInfo, pAllocator, pSurface,
	    offsetof(struct driver_calls, CreateDisplayPlaneSurfaceKHR));
}

SHOWN VkResult VKAPI_CALL
vkCreateEvent(VkDevice device, const VkEventCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkEvent* pEvent)
{
	return DEVICE(device)->CreateEvent(device, pCreateInfo, pAllocator,
	    pEvent);
}

SHOWN VkResult VKAPI_CALL
vkCreateFence(VkDevice device, const VkFenceCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkFence* pFence)
{
	return DEVICE(device)->CreateFence(device, pCreateInfo, pAllocator,
	    pFence);
}

SHOWN VkResult VKAPI_CALL
vkCreateFramebuffer(VkDevice device, const VkFramebufferCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkFramebuffer*
    pFramebuffer)
{
	return DEVICE(device)->CreateFramebuffer(device, pCreateInfo, pAllocator,
	    pFramebuffer);
}

VkResult VKAPI_CALL
vkCreateGpaSessionAMD(VkDevice device, const VkGpaSessionCreateInfoAMD*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkGpaSessionAMD*
    pGpaSession)
{
	return DEVICE(device)->CreateGpaSessionAMD(device, pCreateInfo, pAllocator,
	    pGpaSession);
}

SHOWN VkResult VKAPI_CALL
vkCreateGraphicsPipelines(VkDevice device, VkPipelineCache pipelineCache,
    uint32_t createInfoCount, const VkGraphicsPipelineCreateInfo* pCreateInfos,
    const VkAllocationCallbacks* pAllocator, VkPipeline* pPipelines)
{
	return DEVICE(device)->CreateGraphicsPipelines(device, pipelineCache,
	    createInfoCount, pCreateInfos, pAllocator, pPipelines);
}

SHOWN VkResult VKAPI_CALL
vkCreateHeadlessSurfaceEXT(VkInstance instance, const
    VkHeadlessSurfaceCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface)
{
	return surface_create(instance, pCreateInfo, pAllocator, pSurface,
	    offsetof(struct driver_calls, CreateHeadlessSurfaceEXT));
}

SHOWN VkResult VKAPI_CALL
vkCreateImage(VkDevice device, const VkImageCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkImage* pImage)
{
	return DEVICE(device)->CreateImage(device, pCreateInfo, pAllocator,
	    pImage);
}

SHOWN VkResult VKAPI_CALL
vkCreateImageView(VkDevice device, const VkImageViewCreateInfo* pCreateInfo,
    const VkAllocationCallbacks* pAllocator, VkImageView* pView)
{
	return DEVICE(device)->CreateImageView(device, pCreateInfo, pAllocator,
	    pView);
}

VkResult VKAPI_CALL
vkCreateIndirectCommandsLayoutEXT(VkDevice device, const
    VkIndirectCommandsLayoutCreateInfoEXT* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkIndirectCommandsLayoutEXT*
    pIndirectCommandsLayout)
{
	return DEVICE(device)->CreateIndirectCommandsLayoutEXT(device, pCreateInfo,
	    pAllocator, pIndirectCommandsLayout);
}

VkResult VKAPI_CALL
vkCreateIndirectCommandsLayoutNV(VkDevice device, const
    VkIndirectCommandsLayoutCreateInfoNV* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkIndirectCommandsLayoutNV*
    pIndirectCommandsLayout)
{
	return DEVICE(device)->CreateIndirectCommandsLayoutNV(device, pCreateInfo,
	    pAllocator, pIndirectCommandsLayout);
}

VkResult VKAPI_CALL
vkCreateIndirectExecutionSetEXT(VkDevice device, const
    VkIndirectExecutionSetCreateInfoEXT* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkIndirectExecutionSetEXT*
    pIndirectExecutionSet)
{
	return DEVICE(device)->CreateIndirectExecutionSetEXT(device, pCreateInfo,
	    pAllocator, pIndirectExecutionSet);
}

VkResult VKAPI_CALL
vkCreateMicromapEXT(VkDevice device, const VkMicromapCreateInfoEXT*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkMicromapEXT*
    pMicromap)
{
	return DEVICE(device)->CreateMicromapEXT(device, pCreateInfo, pAllocator,
	    pMicromap);
}

VkResult VKAPI_CALL
vkCreateOpticalFlowSessionNV(VkDevice device, const
    VkOpticalFlowSessionCreateInfoNV* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkOpticalFlowSessionNV* pSession)
{
	return DEVICE(device)->CreateOpticalFlowSessionNV(device, pCreateInfo,
	    pAllocator, pSession);
}

VkResult VKAPI_CALL
vkCreatePipelineBinariesKHR(VkDevice device, const
    VkPipelineBinaryCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkPipelineBinaryHandlesInfoKHR* pBinaries)
{
	return DEVICE(device)->CreatePipelineBinariesKHR(device, pCreateInfo,
	    pAllocator, pBinaries);
}

SHOWN VkResult VKAPI_CALL
vkCreatePipelineCache(VkDevice device, const VkPipelineCacheCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkPipelineCache*
    pPipelineCache)
{
	return DEVICE(device)->CreatePipelineCache(device, pCreateInfo, pAllocator,
	    pPipelineCache);
}

SHOWN VkResult VKAPI_CALL
vkCreatePipelineLayout(VkDevice device, const VkPipelineLayoutCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkPipelineLayout*
    pPipelineLayout)
{
	return DEVICE(device)->CreatePipelineLayout(device, pCreateInfo, pAllocator,
	    pPipelineLayout);
}

SHOWN VkResult VKAPI_CALL
vkCreatePrivateDataSlot(VkDevice device, const VkPrivateDataSlotCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkPrivateDataSlot*
    pPrivateDataSlot)
{
	return DEVICE(device)->CreatePrivateDataSlot(device, pCreateInfo, pAllocator,
	    pPrivateDataSlot);
}

VkResult VKAPI_CALL
vkCreatePrivateDataSlotEXT(VkDevice device, const VkPrivateDataSlotCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkPrivateDataSlot*
    pPrivateDataSlot)
{
	return DEVICE(device)->CreatePrivateDataSlotEXT(device, pCreateInfo,
	    pAllocator, pPrivateDataSlot);
}

SHOWN VkResult VKAPI_CALL
vkCreateQueryPool(VkDevice device, const VkQueryPoolCreateInfo* pCreateInfo,
    const VkAllocationCallbacks* pAllocator, VkQueryPool* pQueryPool)
{
	return DEVICE(device)->CreateQueryPool(device, pCreateInfo, pAllocator,
	    pQueryPool);
}

VkResult VKAPI_CALL
vkCreateRayTracingPipelinesKHR(VkDevice device, VkDeferredOperationKHR
    deferredOperation, VkPipelineCache pipelineCache, uint32_t createInfoCount,
    const VkRayTracingPipelineCreateInfoKHR* pCreateInfos, const
    VkAllocationCallbacks* pAllocator, VkPipeline* pPipelines)
{
	return DEVICE(device)->CreateRayTracingPipelinesKHR(device, deferredOperation,
	    pipelineCache, createInfoCount, pCreateInfos, pAllocator,
	    pPipelines);
}

VkResult VKAPI_CALL
vkCreateRayTracingPipelinesNV(VkDevice device, VkPipelineCache pipelineCache,
    uint32_t createInfoCount, const VkRayTracingPipelineCreateInfoNV*
    pCreateInfos, const VkAllocationCallbacks* pAllocator, VkPipeline*
    pPipelines)
{
	return DEVICE(device)->CreateRayTracingPipelinesNV(device, pipelineCache,
	    createInfoCount, pCreateInfos, pAllocator, pPipelines);
}

SHOWN VkResult VKAPI_CALL
vkCreateRenderPass(VkDevice device, const VkRenderPassCreateInfo* pCreateInfo,
    const VkAllocationCallbacks* pAllocator, VkRenderPass* pRenderPass)
{
	return DEVICE(device)->CreateRenderPass(device, pCreateInfo, pAllocator,
	    pRenderPass);
}

SHOWN VkResult VKAPI_CALL
vkCreateRenderPass2(VkDevice device, const VkRenderPassCreateInfo2*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkRenderPass*
    pRenderPass)
{
	return DEVICE(device)->CreateRenderPass2(device, pCreateInfo, pAllocator,
	    pRenderPass);
}

VkResult VKAPI_CALL
vkCreateRenderPass2KHR(VkDevice device, const VkRenderPassCreateInfo2*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkRenderPass*
    pRenderPass)
{
	return DEVICE(device)->CreateRenderPass2KHR(device, pCreateInfo, pAllocator,
	    pRenderPass);
}

SHOWN VkResult VKAPI_CALL
vkCreateSampler(VkDevice device, const VkSamplerCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkSampler* pSampler)
{
	return DEVICE(device)->CreateSampler(device, pCreateInfo, pAllocator,
	    pSampler);
}

SHOWN VkResult VKAPI_CALL
vkCreateSamplerYcbcrConversion(VkDevice device, const
    VkSamplerYcbcrConversionCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkSamplerYcbcrConversion*
    pYcbcrConversion)
{
	return DEVICE(device)->CreateSamplerYcbcrConversion(device, pCreateInfo,
	    pAllocator, pYcbcrConversion);
}

VkResult VKAPI_CALL
vkCreateSamplerYcbcrConversionKHR(VkDevice device, const
    VkSamplerYcbcrConversionCreateInfo* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkSamplerYcbcrConversion*
    pYcbcrConversion)
{
	return DEVICE(device)->CreateSamplerYcbcrConversionKHR(device, pCreateInfo,
	    pAllocator, pYcbcrConversion);
}

SHOWN VkResult VKAPI_CALL
vkCreateSemaphore(VkDevice device, const VkSemaphoreCreateInfo* pCreateInfo,
    const VkAllocationCallbacks* pAllocator, VkSemaphore* pSemaphore)
{
	return DEVICE(device)->CreateSemaphore(device, pCreateInfo, pAllocator,
	    pSemaphore);
}

VkResult VKAPI_CALL
vkCreateShaderInstrumentationARM(VkDevice device, const
    VkShaderInstrumentationCreateInfoARM* pCreateInfo, const
    VkAllocationCallbacks* pAllocator, VkShaderInstrumentationARM*
    pInstrumentation)
{
	return DEVICE(device)->CreateShaderInstrumentationARM(device, pCreateInfo,
	    pAllocator, pInstrumentation);
}

SHOWN VkResult VKAPI_CALL
vkCreateShaderModule(VkDevice device, const VkShaderModuleCreateInfo*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkShaderModule*
    pShaderModule)
{
	return DEVICE(device)->CreateShaderModule(device, pCreateInfo, pAllocator,
	    pShaderModule);
}

VkResult VKAPI_CALL
vkCreateShadersEXT(VkDevice device, uint32_t createInfoCount, const
    VkShaderCreateInfoEXT* pCreateInfos, const VkAllocationCallbacks*
    pAllocator, VkShaderEXT* pShaders)
{
	return DEVICE(device)->CreateShadersEXT(device, createInfoCount, pCreateInfos,
	    pAllocator, pShaders);
}

VkResult VKAPI_CALL
vkCreateTensorARM(VkDevice device, const VkTensorCreateInfoARM* pCreateInfo,
    const VkAllocationCallbacks* pAllocator, VkTensorARM* pTensor)
{
	return DEVICE(device)->CreateTensorARM(device, pCreateInfo, pAllocator,
	    pTensor);
}

VkResult VKAPI_CALL
vkCreateTensorViewARM(VkDevice device, const VkTensorViewCreateInfoARM*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkTensorViewARM*
    pView)
{
	return DEVICE(device)->CreateTensorViewARM(device, pCreateInfo, pAllocator,
	    pView);
}

VkResult VKAPI_CALL
vkCreateValidationCacheEXT(VkDevice device, const
    VkValidationCacheCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkValidationCacheEXT* pValidationCache)
{
	return DEVICE(device)->CreateValidationCacheEXT(device, pCreateInfo,
	    pAllocator, pValidationCache);
}

SHOWN VkResult VKAPI_CALL
vkCreateWaylandSurfaceKHR(VkInstance instance, const
    VkWaylandSurfaceCreateInfoKHR* pCreateInfo, const VkAllocationCallbacks*
    pAllocator, VkSurfaceKHR* pSurface)
{
	return surface_create(instance, pCreateInfo, pAllocator, pSurface,
	    offsetof(struct driver_calls, CreateWaylandSurfaceKHR));
}

SHOWN VkResult VKAPI_CALL
vkCreateXcbSurfaceKHR(VkInstance instance, const VkXcbSurfaceCreateInfoKHR*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkSurfaceKHR*
    pSurface)
{
	return surface_create(instance, pCreateInfo, pAllocator, pSurface,
	    offsetof(struct driver_calls, CreateXcbSurfaceKHR));
}

SHOWN VkResult VKAPI_CALL
vkCreateXlibSurfaceKHR(VkInstance instance, const VkXlibSurfaceCreateInfoKHR*
    pCreateInfo, const VkAllocationCallbacks* pAllocator, VkSurfaceKHR*
    pSurface)
{
	return surface_create(instance, pCreateInfo, pAllocator, pSurface,
	    offsetof(struct driver_calls, CreateXlibSurfaceKHR));
}

VkResult VKAPI_CALL
vkDeferredOperationJoinKHR(VkDevice device, VkDeferredOperationKHR operation)
{
	return DEVICE(device)->DeferredOperationJoinKHR(device, operation);
}

void VKAPI_CALL
vkDestroyAccelerationStructureKHR(VkDevice device, VkAccelerationStructureKHR
    accelerationStructure, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyAccelerationStructureKHR(device, accelerationStructure,
	    pAllocator);
}

void VKAPI_CALL
vkDestroyAccelerationStructureNV(VkDevice device, VkAccelerationStructureNV
    accelerationStructure, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyAccelerationStructureNV(device, accelerationStructure,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyBuffer(VkDevice device, VkBuffer buffer, const VkAllocationCallbacks*
    pAllocator)
{
	DEVICE(device)->DestroyBuffer(device, buffer, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyBufferView(VkDevice device, VkBufferView bufferView, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyBufferView(device, bufferView, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyCommandPool(VkDevice device, VkCommandPool commandPool, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyCommandPool(device, commandPool, pAllocator);
}

void VKAPI_CALL
vkDestroyCuFunctionNVX(VkDevice device, VkCuFunctionNVX function, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyCuFunctionNVX(device, function, pAllocator);
}

void VKAPI_CALL
vkDestroyCuModuleNVX(VkDevice device, VkCuModuleNVX module, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyCuModuleNVX(device, module, pAllocator);
}

void VKAPI_CALL
vkDestroyDataGraphPipelineSessionARM(VkDevice device,
    VkDataGraphPipelineSessionARM session, const VkAllocationCallbacks*
    pAllocator)
{
	DEVICE(device)->DestroyDataGraphPipelineSessionARM(device, session,
	    pAllocator);
}

void VKAPI_CALL
vkDestroyDeferredOperationKHR(VkDevice device, VkDeferredOperationKHR
    operation, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyDeferredOperationKHR(device, operation,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyDescriptorPool(VkDevice device, VkDescriptorPool descriptorPool, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyDescriptorPool(device, descriptorPool,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyDescriptorSetLayout(VkDevice device, VkDescriptorSetLayout
    descriptorSetLayout, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyDescriptorSetLayout(device, descriptorSetLayout,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyDescriptorUpdateTemplate(VkDevice device, VkDescriptorUpdateTemplate
    descriptorUpdateTemplate, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyDescriptorUpdateTemplate(device,
	    descriptorUpdateTemplate, pAllocator);
}

void VKAPI_CALL
vkDestroyDescriptorUpdateTemplateKHR(VkDevice device,
    VkDescriptorUpdateTemplate descriptorUpdateTemplate, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyDescriptorUpdateTemplateKHR(device,
	    descriptorUpdateTemplate, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyEvent(VkDevice device, VkEvent event, const VkAllocationCallbacks*
    pAllocator)
{
	DEVICE(device)->DestroyEvent(device, event, pAllocator);
}

void VKAPI_CALL
vkDestroyExternalComputeQueueNV(VkDevice device, VkExternalComputeQueueNV
    externalQueue, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyExternalComputeQueueNV(device, externalQueue,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyFence(VkDevice device, VkFence fence, const VkAllocationCallbacks*
    pAllocator)
{
	DEVICE(device)->DestroyFence(device, fence, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyFramebuffer(VkDevice device, VkFramebuffer framebuffer, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyFramebuffer(device, framebuffer, pAllocator);
}

void VKAPI_CALL
vkDestroyGpaSessionAMD(VkDevice device, VkGpaSessionAMD gpaSession, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyGpaSessionAMD(device, gpaSession, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyImage(VkDevice device, VkImage image, const VkAllocationCallbacks*
    pAllocator)
{
	DEVICE(device)->DestroyImage(device, image, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyImageView(VkDevice device, VkImageView imageView, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyImageView(device, imageView, pAllocator);
}

void VKAPI_CALL
vkDestroyIndirectCommandsLayoutEXT(VkDevice device, VkIndirectCommandsLayoutEXT
    indirectCommandsLayout, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyIndirectCommandsLayoutEXT(device,
	    indirectCommandsLayout, pAllocator);
}

void VKAPI_CALL
vkDestroyIndirectCommandsLayoutNV(VkDevice device, VkIndirectCommandsLayoutNV
    indirectCommandsLayout, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyIndirectCommandsLayoutNV(device,
	    indirectCommandsLayout, pAllocator);
}

void VKAPI_CALL
vkDestroyIndirectExecutionSetEXT(VkDevice device, VkIndirectExecutionSetEXT
    indirectExecutionSet, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyIndirectExecutionSetEXT(device, indirectExecutionSet,
	    pAllocator);
}

void VKAPI_CALL
vkDestroyMicromapEXT(VkDevice device, VkMicromapEXT micromap, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyMicromapEXT(device, micromap, pAllocator);
}

void VKAPI_CALL
vkDestroyOpticalFlowSessionNV(VkDevice device, VkOpticalFlowSessionNV session,
    const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyOpticalFlowSessionNV(device, session,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyPipeline(VkDevice device, VkPipeline pipeline, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyPipeline(device, pipeline, pAllocator);
}

void VKAPI_CALL
vkDestroyPipelineBinaryKHR(VkDevice device, VkPipelineBinaryKHR pipelineBinary,
    const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyPipelineBinaryKHR(device, pipelineBinary,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyPipelineCache(VkDevice device, VkPipelineCache pipelineCache, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyPipelineCache(device, pipelineCache, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyPipelineLayout(VkDevice device, VkPipelineLayout pipelineLayout, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyPipelineLayout(device, pipelineLayout,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyPrivateDataSlot(VkDevice device, VkPrivateDataSlot privateDataSlot,
    const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyPrivateDataSlot(device, privateDataSlot,
	    pAllocator);
}

void VKAPI_CALL
vkDestroyPrivateDataSlotEXT(VkDevice device, VkPrivateDataSlot privateDataSlot,
    const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyPrivateDataSlotEXT(device, privateDataSlot,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyQueryPool(VkDevice device, VkQueryPool queryPool, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyQueryPool(device, queryPool, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyRenderPass(VkDevice device, VkRenderPass renderPass, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyRenderPass(device, renderPass, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroySampler(VkDevice device, VkSampler sampler, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroySampler(device, sampler, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroySamplerYcbcrConversion(VkDevice device, VkSamplerYcbcrConversion
    ycbcrConversion, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroySamplerYcbcrConversion(device, ycbcrConversion,
	    pAllocator);
}

void VKAPI_CALL
vkDestroySamplerYcbcrConversionKHR(VkDevice device, VkSamplerYcbcrConversion
    ycbcrConversion, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroySamplerYcbcrConversionKHR(device, ycbcrConversion,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroySemaphore(VkDevice device, VkSemaphore semaphore, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroySemaphore(device, semaphore, pAllocator);
}

void VKAPI_CALL
vkDestroyShaderEXT(VkDevice device, VkShaderEXT shader, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyShaderEXT(device, shader, pAllocator);
}

void VKAPI_CALL
vkDestroyShaderInstrumentationARM(VkDevice device, VkShaderInstrumentationARM
    instrumentation, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyShaderInstrumentationARM(device, instrumentation,
	    pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroyShaderModule(VkDevice device, VkShaderModule shaderModule, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyShaderModule(device, shaderModule, pAllocator);
}

SHOWN void VKAPI_CALL
vkDestroySwapchainKHR(VkDevice device, VkSwapchainKHR swapchain, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroySwapchainKHR(device, swapchain, pAllocator);
}

void VKAPI_CALL
vkDestroyTensorARM(VkDevice device, VkTensorARM tensor, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyTensorARM(device, tensor, pAllocator);
}

void VKAPI_CALL
vkDestroyTensorViewARM(VkDevice device, VkTensorViewARM tensorView, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyTensorViewARM(device, tensorView, pAllocator);
}

void VKAPI_CALL
vkDestroyValidationCacheEXT(VkDevice device, VkValidationCacheEXT
    validationCache, const VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->DestroyValidationCacheEXT(device, validationCache,
	    pAllocator);
}

SHOWN VkResult VKAPI_CALL
vkDeviceWaitIdle(VkDevice device)
{
	return DEVICE(device)->DeviceWaitIdle(device);
}

VkResult VKAPI_CALL
vkDisplayPowerControlEXT(VkDevice device, VkDisplayKHR display, const
    VkDisplayPowerInfoEXT* pDisplayPowerInfo)
{
	return DEVICE(device)->DisplayPowerControlEXT(device, display,
	    pDisplayPowerInfo);
}

SHOWN VkResult VKAPI_CALL
vkEndCommandBuffer(VkCommandBuffer commandBuffer)
{
	return DEVICE(commandBuffer)->EndCommandBuffer(commandBuffer);
}

VkResult VKAPI_CALL
vkEnumeratePhysicalDeviceGroupsKHR(VkInstance instance, uint32_t*
    pPhysicalDeviceGroupCount, VkPhysicalDeviceGroupProperties*
    pPhysicalDeviceGroupProperties)
{
	return vkEnumeratePhysicalDeviceGroups(instance, pPhysicalDeviceGroupCount,
	    pPhysicalDeviceGroupProperties);
}

VkResult VKAPI_CALL
vkEnumeratePhysicalDeviceQueueFamilyPerformanceCountersByRegionARM(VkPhysicalDevice physicalDevice, uint32_t queueFamilyIndex, uint32_t* pCounterCount, VkPerformanceCounterARM* pCounters, VkPerformanceCounterDescriptionARM* pCounterDescriptions)
{
	return PHYSICAL(physicalDevice)->calls->EnumeratePhysicalDeviceQueueFamilyPerformanceCountersByRegionARM(PHYSICAL(physicalDevice)->real, queueFamilyIndex, pCounterCount, pCounters, pCounterDescriptions);
}

VkResult VKAPI_CALL
vkEnumeratePhysicalDeviceQueueFamilyPerformanceQueryCountersKHR(VkPhysicalDevice physicalDevice, uint32_t queueFamilyIndex, uint32_t* pCounterCount, VkPerformanceCounterKHR* pCounters, VkPerformanceCounterDescriptionKHR* pCounterDescriptions)
{
	return PHYSICAL(physicalDevice)->calls->EnumeratePhysicalDeviceQueueFamilyPerformanceQueryCountersKHR(PHYSICAL(physicalDevice)->real, queueFamilyIndex, pCounterCount, pCounters, pCounterDescriptions);
}

VkResult VKAPI_CALL
vkEnumeratePhysicalDeviceShaderInstrumentationMetricsARM(VkPhysicalDevice
    physicalDevice, uint32_t* pDescriptionCount,
    VkShaderInstrumentationMetricDescriptionARM* pDescriptions)
{
	return PHYSICAL(physicalDevice)->calls->EnumeratePhysicalDeviceShaderInstrumentationMetricsARM(PHYSICAL(physicalDevice)->real, pDescriptionCount, pDescriptions);
}

SHOWN VkResult VKAPI_CALL
vkFlushMappedMemoryRanges(VkDevice device, uint32_t memoryRangeCount, const
    VkMappedMemoryRange* pMemoryRanges)
{
	return DEVICE(device)->FlushMappedMemoryRanges(device, memoryRangeCount,
	    pMemoryRanges);
}

SHOWN void VKAPI_CALL
vkFreeCommandBuffers(VkDevice device, VkCommandPool commandPool, uint32_t
    commandBufferCount, const VkCommandBuffer* pCommandBuffers)
{
	DEVICE(device)->FreeCommandBuffers(device, commandPool, commandBufferCount,
	    pCommandBuffers);
}

SHOWN VkResult VKAPI_CALL
vkFreeDescriptorSets(VkDevice device, VkDescriptorPool descriptorPool, uint32_t
    descriptorSetCount, const VkDescriptorSet* pDescriptorSets)
{
	return DEVICE(device)->FreeDescriptorSets(device, descriptorPool,
	    descriptorSetCount, pDescriptorSets);
}

SHOWN void VKAPI_CALL
vkFreeMemory(VkDevice device, VkDeviceMemory memory, const
    VkAllocationCallbacks* pAllocator)
{
	DEVICE(device)->FreeMemory(device, memory, pAllocator);
}

void VKAPI_CALL
vkGetAccelerationStructureBuildSizesKHR(VkDevice device,
    VkAccelerationStructureBuildTypeKHR buildType, const
    VkAccelerationStructureBuildGeometryInfoKHR* pBuildInfo, const uint32_t*
    pMaxPrimitiveCounts, VkAccelerationStructureBuildSizesInfoKHR* pSizeInfo)
{
	DEVICE(device)->GetAccelerationStructureBuildSizesKHR(device, buildType,
	    pBuildInfo, pMaxPrimitiveCounts, pSizeInfo);
}

VkDeviceAddress VKAPI_CALL
vkGetAccelerationStructureDeviceAddressKHR(VkDevice device, const
    VkAccelerationStructureDeviceAddressInfoKHR* pInfo)
{
	return DEVICE(device)->GetAccelerationStructureDeviceAddressKHR(device,
	    pInfo);
}

VkResult VKAPI_CALL
vkGetAccelerationStructureHandleNV(VkDevice device, VkAccelerationStructureNV
    accelerationStructure, size_t dataSize, void* pData)
{
	return DEVICE(device)->GetAccelerationStructureHandleNV(device,
	    accelerationStructure, dataSize, pData);
}

void VKAPI_CALL
vkGetAccelerationStructureMemoryRequirementsNV(VkDevice device, const
    VkAccelerationStructureMemoryRequirementsInfoNV* pInfo,
    VkMemoryRequirements2* pMemoryRequirements)
{
	DEVICE(device)->GetAccelerationStructureMemoryRequirementsNV(device, pInfo,
	    pMemoryRequirements);
}

VkResult VKAPI_CALL
vkGetAccelerationStructureOpaqueCaptureDescriptorDataEXT(VkDevice device, const
    VkAccelerationStructureCaptureDescriptorDataInfoEXT* pInfo, void* pData)
{
	return DEVICE(device)->GetAccelerationStructureOpaqueCaptureDescriptorDataEXT(device, pInfo, pData);
}

VkResult VKAPI_CALL
vkGetApplicationDriverStateDataNV(VkPhysicalDevice physicalDevice, size_t*
    pDataSize, void* pData)
{
	return PHYSICAL(physicalDevice)->calls->GetApplicationDriverStateDataNV(PHYSICAL(physicalDevice)->real, pDataSize, pData);
}

SHOWN VkDeviceAddress VKAPI_CALL
vkGetBufferDeviceAddress(VkDevice device, const VkBufferDeviceAddressInfo*
    pInfo)
{
	return DEVICE(device)->GetBufferDeviceAddress(device, pInfo);
}

VkDeviceAddress VKAPI_CALL
vkGetBufferDeviceAddressEXT(VkDevice device, const VkBufferDeviceAddressInfo*
    pInfo)
{
	return DEVICE(device)->GetBufferDeviceAddressEXT(device, pInfo);
}

VkDeviceAddress VKAPI_CALL
vkGetBufferDeviceAddressKHR(VkDevice device, const VkBufferDeviceAddressInfo*
    pInfo)
{
	return DEVICE(device)->GetBufferDeviceAddressKHR(device, pInfo);
}

SHOWN void VKAPI_CALL
vkGetBufferMemoryRequirements(VkDevice device, VkBuffer buffer,
    VkMemoryRequirements* pMemoryRequirements)
{
	DEVICE(device)->GetBufferMemoryRequirements(device, buffer,
	    pMemoryRequirements);
}

SHOWN void VKAPI_CALL
vkGetBufferMemoryRequirements2(VkDevice device, const
    VkBufferMemoryRequirementsInfo2* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetBufferMemoryRequirements2(device, pInfo,
	    pMemoryRequirements);
}

void VKAPI_CALL
vkGetBufferMemoryRequirements2KHR(VkDevice device, const
    VkBufferMemoryRequirementsInfo2* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetBufferMemoryRequirements2KHR(device, pInfo,
	    pMemoryRequirements);
}

SHOWN uint64_t VKAPI_CALL
vkGetBufferOpaqueCaptureAddress(VkDevice device, const
    VkBufferDeviceAddressInfo* pInfo)
{
	return DEVICE(device)->GetBufferOpaqueCaptureAddress(device, pInfo);
}

uint64_t VKAPI_CALL
vkGetBufferOpaqueCaptureAddressKHR(VkDevice device, const
    VkBufferDeviceAddressInfo* pInfo)
{
	return DEVICE(device)->GetBufferOpaqueCaptureAddressKHR(device, pInfo);
}

VkResult VKAPI_CALL
vkGetBufferOpaqueCaptureDescriptorDataEXT(VkDevice device, const
    VkBufferCaptureDescriptorDataInfoEXT* pInfo, void* pData)
{
	return DEVICE(device)->GetBufferOpaqueCaptureDescriptorDataEXT(device, pInfo,
	    pData);
}

VkResult VKAPI_CALL
vkGetCalibratedTimestampsEXT(VkDevice device, uint32_t timestampCount, const
    VkCalibratedTimestampInfoKHR* pTimestampInfos, uint64_t* pTimestamps,
    uint64_t* pMaxDeviation)
{
	return DEVICE(device)->GetCalibratedTimestampsEXT(device, timestampCount,
	    pTimestampInfos, pTimestamps, pMaxDeviation);
}

VkResult VKAPI_CALL
vkGetCalibratedTimestampsKHR(VkDevice device, uint32_t timestampCount, const
    VkCalibratedTimestampInfoKHR* pTimestampInfos, uint64_t* pTimestamps,
    uint64_t* pMaxDeviation)
{
	return DEVICE(device)->GetCalibratedTimestampsKHR(device, timestampCount,
	    pTimestampInfos, pTimestamps, pMaxDeviation);
}

void VKAPI_CALL
vkGetClusterAccelerationStructureBuildSizesNV(VkDevice device, const
    VkClusterAccelerationStructureInputInfoNV* pInfo,
    VkAccelerationStructureBuildSizesInfoKHR* pSizeInfo)
{
	DEVICE(device)->GetClusterAccelerationStructureBuildSizesNV(device, pInfo,
	    pSizeInfo);
}

void VKAPI_CALL
vkGetCommandBufferInternalHandleNV(VkCommandBuffer commandBuffer,
    VkInternalHandleNV* pHandle)
{
	DEVICE(commandBuffer)->GetCommandBufferInternalHandleNV(commandBuffer,
	    pHandle);
}

VkResult VKAPI_CALL
vkGetDataGraphPipelineAvailablePropertiesARM(VkDevice device, const
    VkDataGraphPipelineInfoARM* pPipelineInfo, uint32_t* pPropertiesCount,
    VkDataGraphPipelinePropertyARM* pProperties)
{
	return DEVICE(device)->GetDataGraphPipelineAvailablePropertiesARM(device,
	    pPipelineInfo, pPropertiesCount, pProperties);
}

VkResult VKAPI_CALL
vkGetDataGraphPipelinePropertiesARM(VkDevice device, const
    VkDataGraphPipelineInfoARM* pPipelineInfo, uint32_t propertiesCount,
    VkDataGraphPipelinePropertyQueryResultARM* pProperties)
{
	return DEVICE(device)->GetDataGraphPipelinePropertiesARM(device,
	    pPipelineInfo, propertiesCount, pProperties);
}

VkResult VKAPI_CALL
vkGetDataGraphPipelineSessionBindPointRequirementsARM(VkDevice device, const
    VkDataGraphPipelineSessionBindPointRequirementsInfoARM* pInfo, uint32_t*
    pBindPointRequirementCount,
    VkDataGraphPipelineSessionBindPointRequirementARM* pBindPointRequirements)
{
	return DEVICE(device)->GetDataGraphPipelineSessionBindPointRequirementsARM(device, pInfo, pBindPointRequirementCount, pBindPointRequirements);
}

void VKAPI_CALL
vkGetDataGraphPipelineSessionMemoryRequirementsARM(VkDevice device, const
    VkDataGraphPipelineSessionMemoryRequirementsInfoARM* pInfo,
    VkMemoryRequirements2* pMemoryRequirements)
{
	DEVICE(device)->GetDataGraphPipelineSessionMemoryRequirementsARM(device,
	    pInfo, pMemoryRequirements);
}

uint32_t VKAPI_CALL
vkGetDeferredOperationMaxConcurrencyKHR(VkDevice device, VkDeferredOperationKHR
    operation)
{
	return DEVICE(device)->GetDeferredOperationMaxConcurrencyKHR(device,
	    operation);
}

VkResult VKAPI_CALL
vkGetDeferredOperationResultKHR(VkDevice device, VkDeferredOperationKHR
    operation)
{
	return DEVICE(device)->GetDeferredOperationResultKHR(device, operation);
}

void VKAPI_CALL
vkGetDescriptorEXT(VkDevice device, const VkDescriptorGetInfoEXT*
    pDescriptorInfo, size_t dataSize, void* pDescriptor)
{
	DEVICE(device)->GetDescriptorEXT(device, pDescriptorInfo, dataSize,
	    pDescriptor);
}

void VKAPI_CALL
vkGetDescriptorSetHostMappingVALVE(VkDevice device, VkDescriptorSet
    descriptorSet, void** ppData)
{
	DEVICE(device)->GetDescriptorSetHostMappingVALVE(device, descriptorSet,
	    ppData);
}

void VKAPI_CALL
vkGetDescriptorSetLayoutBindingOffsetEXT(VkDevice device, VkDescriptorSetLayout
    layout, uint32_t binding, VkDeviceSize* pOffset)
{
	DEVICE(device)->GetDescriptorSetLayoutBindingOffsetEXT(device, layout,
	    binding, pOffset);
}

void VKAPI_CALL
vkGetDescriptorSetLayoutHostMappingInfoVALVE(VkDevice device, const
    VkDescriptorSetBindingReferenceVALVE* pBindingReference,
    VkDescriptorSetLayoutHostMappingInfoVALVE* pHostMapping)
{
	DEVICE(device)->GetDescriptorSetLayoutHostMappingInfoVALVE(device,
	    pBindingReference, pHostMapping);
}

void VKAPI_CALL
vkGetDescriptorSetLayoutSizeEXT(VkDevice device, VkDescriptorSetLayout layout,
    VkDeviceSize* pLayoutSizeInBytes)
{
	DEVICE(device)->GetDescriptorSetLayoutSizeEXT(device, layout,
	    pLayoutSizeInBytes);
}

SHOWN void VKAPI_CALL
vkGetDescriptorSetLayoutSupport(VkDevice device, const
    VkDescriptorSetLayoutCreateInfo* pCreateInfo, VkDescriptorSetLayoutSupport*
    pSupport)
{
	DEVICE(device)->GetDescriptorSetLayoutSupport(device, pCreateInfo,
	    pSupport);
}

void VKAPI_CALL
vkGetDescriptorSetLayoutSupportKHR(VkDevice device, const
    VkDescriptorSetLayoutCreateInfo* pCreateInfo, VkDescriptorSetLayoutSupport*
    pSupport)
{
	DEVICE(device)->GetDescriptorSetLayoutSupportKHR(device, pCreateInfo,
	    pSupport);
}

void VKAPI_CALL
vkGetDeviceAccelerationStructureCompatibilityKHR(VkDevice device, const
    VkAccelerationStructureVersionInfoKHR* pVersionInfo,
    VkAccelerationStructureCompatibilityKHR* pCompatibility)
{
	DEVICE(device)->GetDeviceAccelerationStructureCompatibilityKHR(device,
	    pVersionInfo, pCompatibility);
}

SHOWN void VKAPI_CALL
vkGetDeviceBufferMemoryRequirements(VkDevice device, const
    VkDeviceBufferMemoryRequirements* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetDeviceBufferMemoryRequirements(device, pInfo,
	    pMemoryRequirements);
}

void VKAPI_CALL
vkGetDeviceBufferMemoryRequirementsKHR(VkDevice device, const
    VkDeviceBufferMemoryRequirements* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetDeviceBufferMemoryRequirementsKHR(device, pInfo,
	    pMemoryRequirements);
}

uint64_t VKAPI_CALL
vkGetDeviceCombinedImageSamplerIndexNVX(VkDevice device, uint64_t
    imageViewIndex, uint64_t samplerIndex)
{
	return DEVICE(device)->GetDeviceCombinedImageSamplerIndexNVX(device,
	    imageViewIndex, samplerIndex);
}

VkResult VKAPI_CALL
vkGetDeviceFaultDebugInfoKHR(VkDevice device, VkDeviceFaultDebugInfoKHR*
    pDebugInfo)
{
	return DEVICE(device)->GetDeviceFaultDebugInfoKHR(device, pDebugInfo);
}

VkResult VKAPI_CALL
vkGetDeviceFaultInfoEXT(VkDevice device, VkDeviceFaultCountsEXT* pFaultCounts,
    VkDeviceFaultInfoEXT* pFaultInfo)
{
	return DEVICE(device)->GetDeviceFaultInfoEXT(device, pFaultCounts,
	    pFaultInfo);
}

VkResult VKAPI_CALL
vkGetDeviceFaultReportsKHR(VkDevice device, uint64_t timeout, uint32_t*
    pFaultCounts, VkDeviceFaultInfoKHR* pFaultInfo)
{
	return DEVICE(device)->GetDeviceFaultReportsKHR(device, timeout, pFaultCounts,
	    pFaultInfo);
}

SHOWN void VKAPI_CALL
vkGetDeviceGroupPeerMemoryFeatures(VkDevice device, uint32_t heapIndex,
    uint32_t localDeviceIndex, uint32_t remoteDeviceIndex,
    VkPeerMemoryFeatureFlags* pPeerMemoryFeatures)
{
	DEVICE(device)->GetDeviceGroupPeerMemoryFeatures(device, heapIndex,
	    localDeviceIndex, remoteDeviceIndex, pPeerMemoryFeatures);
}

void VKAPI_CALL
vkGetDeviceGroupPeerMemoryFeaturesKHR(VkDevice device, uint32_t heapIndex,
    uint32_t localDeviceIndex, uint32_t remoteDeviceIndex,
    VkPeerMemoryFeatureFlags* pPeerMemoryFeatures)
{
	DEVICE(device)->GetDeviceGroupPeerMemoryFeaturesKHR(device, heapIndex,
	    localDeviceIndex, remoteDeviceIndex, pPeerMemoryFeatures);
}

SHOWN VkResult VKAPI_CALL
vkGetDeviceGroupPresentCapabilitiesKHR(VkDevice device,
    VkDeviceGroupPresentCapabilitiesKHR* pDeviceGroupPresentCapabilities)
{
	return DEVICE(device)->GetDeviceGroupPresentCapabilitiesKHR(device,
	    pDeviceGroupPresentCapabilities);
}

SHOWN void VKAPI_CALL
vkGetDeviceImageMemoryRequirements(VkDevice device, const
    VkDeviceImageMemoryRequirements* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetDeviceImageMemoryRequirements(device, pInfo,
	    pMemoryRequirements);
}

void VKAPI_CALL
vkGetDeviceImageMemoryRequirementsKHR(VkDevice device, const
    VkDeviceImageMemoryRequirements* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetDeviceImageMemoryRequirementsKHR(device, pInfo,
	    pMemoryRequirements);
}

SHOWN void VKAPI_CALL
vkGetDeviceImageSparseMemoryRequirements(VkDevice device, const
    VkDeviceImageMemoryRequirements* pInfo, uint32_t*
    pSparseMemoryRequirementCount, VkSparseImageMemoryRequirements2*
    pSparseMemoryRequirements)
{
	DEVICE(device)->GetDeviceImageSparseMemoryRequirements(device, pInfo,
	    pSparseMemoryRequirementCount, pSparseMemoryRequirements);
}

void VKAPI_CALL
vkGetDeviceImageSparseMemoryRequirementsKHR(VkDevice device, const
    VkDeviceImageMemoryRequirements* pInfo, uint32_t*
    pSparseMemoryRequirementCount, VkSparseImageMemoryRequirements2*
    pSparseMemoryRequirements)
{
	DEVICE(device)->GetDeviceImageSparseMemoryRequirementsKHR(device, pInfo,
	    pSparseMemoryRequirementCount, pSparseMemoryRequirements);
}

SHOWN void VKAPI_CALL
vkGetDeviceImageSubresourceLayout(VkDevice device, const
    VkDeviceImageSubresourceInfo* pInfo, VkSubresourceLayout2* pLayout)
{
	DEVICE(device)->GetDeviceImageSubresourceLayout(device, pInfo, pLayout);
}

void VKAPI_CALL
vkGetDeviceImageSubresourceLayoutKHR(VkDevice device, const
    VkDeviceImageSubresourceInfo* pInfo, VkSubresourceLayout2* pLayout)
{
	DEVICE(device)->GetDeviceImageSubresourceLayoutKHR(device, pInfo,
	    pLayout);
}

void VKAPI_CALL
vkGetDeviceInternalHandleNV(VkDevice device, VkInternalHandleNV* pHandle)
{
	DEVICE(device)->GetDeviceInternalHandleNV(device, pHandle);
}

SHOWN void VKAPI_CALL
vkGetDeviceMemoryCommitment(VkDevice device, VkDeviceMemory memory,
    VkDeviceSize* pCommittedMemoryInBytes)
{
	DEVICE(device)->GetDeviceMemoryCommitment(device, memory,
	    pCommittedMemoryInBytes);
}

SHOWN uint64_t VKAPI_CALL
vkGetDeviceMemoryOpaqueCaptureAddress(VkDevice device, const
    VkDeviceMemoryOpaqueCaptureAddressInfo* pInfo)
{
	return DEVICE(device)->GetDeviceMemoryOpaqueCaptureAddress(device,
	    pInfo);
}

uint64_t VKAPI_CALL
vkGetDeviceMemoryOpaqueCaptureAddressKHR(VkDevice device, const
    VkDeviceMemoryOpaqueCaptureAddressInfo* pInfo)
{
	return DEVICE(device)->GetDeviceMemoryOpaqueCaptureAddressKHR(device,
	    pInfo);
}

void VKAPI_CALL
vkGetDeviceMicromapCompatibilityEXT(VkDevice device, const
    VkMicromapVersionInfoEXT* pVersionInfo,
    VkAccelerationStructureCompatibilityKHR* pCompatibility)
{
	DEVICE(device)->GetDeviceMicromapCompatibilityEXT(device, pVersionInfo,
	    pCompatibility);
}

VkResult VKAPI_CALL
vkGetDeviceSubpassShadingMaxWorkgroupSizeHUAWEI(VkDevice device, VkRenderPass
    renderpass, VkExtent2D* pMaxWorkgroupSize)
{
	return DEVICE(device)->GetDeviceSubpassShadingMaxWorkgroupSizeHUAWEI(device,
	    renderpass, pMaxWorkgroupSize);
}

void VKAPI_CALL
vkGetDeviceTensorMemoryRequirementsARM(VkDevice device, const
    VkDeviceTensorMemoryRequirementsARM* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetDeviceTensorMemoryRequirementsARM(device, pInfo,
	    pMemoryRequirements);
}

SHOWN VkResult VKAPI_CALL
vkGetDisplayModeProperties2KHR(VkPhysicalDevice physicalDevice, VkDisplayKHR
    display, uint32_t* pPropertyCount, VkDisplayModeProperties2KHR* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetDisplayModeProperties2KHR(PHYSICAL(physicalDevice)->real, display, pPropertyCount, pProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetDisplayModePropertiesKHR(VkPhysicalDevice physicalDevice, VkDisplayKHR
    display, uint32_t* pPropertyCount, VkDisplayModePropertiesKHR* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetDisplayModePropertiesKHR(PHYSICAL(physicalDevice)->real, display, pPropertyCount, pProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetDisplayPlaneCapabilities2KHR(VkPhysicalDevice physicalDevice, const
    VkDisplayPlaneInfo2KHR* pDisplayPlaneInfo, VkDisplayPlaneCapabilities2KHR*
    pCapabilities)
{
	return PHYSICAL(physicalDevice)->calls->GetDisplayPlaneCapabilities2KHR(PHYSICAL(physicalDevice)->real, pDisplayPlaneInfo, pCapabilities);
}

SHOWN VkResult VKAPI_CALL
vkGetDisplayPlaneCapabilitiesKHR(VkPhysicalDevice physicalDevice,
    VkDisplayModeKHR mode, uint32_t planeIndex, VkDisplayPlaneCapabilitiesKHR*
    pCapabilities)
{
	return PHYSICAL(physicalDevice)->calls->GetDisplayPlaneCapabilitiesKHR(PHYSICAL(physicalDevice)->real, mode, planeIndex, pCapabilities);
}

SHOWN VkResult VKAPI_CALL
vkGetDisplayPlaneSupportedDisplaysKHR(VkPhysicalDevice physicalDevice, uint32_t
    planeIndex, uint32_t* pDisplayCount, VkDisplayKHR* pDisplays)
{
	return PHYSICAL(physicalDevice)->calls->GetDisplayPlaneSupportedDisplaysKHR(PHYSICAL(physicalDevice)->real, planeIndex, pDisplayCount, pDisplays);
}

VkResult VKAPI_CALL
vkGetDrmDisplayEXT(VkPhysicalDevice physicalDevice, int32_t drmFd, uint32_t
    connectorId, VkDisplayKHR* display)
{
	return PHYSICAL(physicalDevice)->calls->GetDrmDisplayEXT(PHYSICAL(physicalDevice)->real, drmFd, connectorId, display);
}

VkResult VKAPI_CALL
vkGetDynamicRenderingTilePropertiesQCOM(VkDevice device, const VkRenderingInfo*
    pRenderingInfo, VkTilePropertiesQCOM* pProperties)
{
	return DEVICE(device)->GetDynamicRenderingTilePropertiesQCOM(device,
	    pRenderingInfo, pProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetEventStatus(VkDevice device, VkEvent event)
{
	return DEVICE(device)->GetEventStatus(device, event);
}

void VKAPI_CALL
vkGetExternalComputeQueueDataNV(VkExternalComputeQueueNV externalQueue,
    VkExternalComputeQueueDataParamsNV* params, void* pData)
{
	DEVICE(externalQueue)->GetExternalComputeQueueDataNV(externalQueue, params,
	    pData);
}

VkResult VKAPI_CALL
vkGetFenceFdKHR(VkDevice device, const VkFenceGetFdInfoKHR* pGetFdInfo, int*
    pFd)
{
	return DEVICE(device)->GetFenceFdKHR(device, pGetFdInfo, pFd);
}

SHOWN VkResult VKAPI_CALL
vkGetFenceStatus(VkDevice device, VkFence fence)
{
	return DEVICE(device)->GetFenceStatus(device, fence);
}

VkResult VKAPI_CALL
vkGetFramebufferTilePropertiesQCOM(VkDevice device, VkFramebuffer framebuffer,
    uint32_t* pPropertiesCount, VkTilePropertiesQCOM* pProperties)
{
	return DEVICE(device)->GetFramebufferTilePropertiesQCOM(device, framebuffer,
	    pPropertiesCount, pProperties);
}

void VKAPI_CALL
vkGetGeneratedCommandsMemoryRequirementsEXT(VkDevice device, const
    VkGeneratedCommandsMemoryRequirementsInfoEXT* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetGeneratedCommandsMemoryRequirementsEXT(device, pInfo,
	    pMemoryRequirements);
}

void VKAPI_CALL
vkGetGeneratedCommandsMemoryRequirementsNV(VkDevice device, const
    VkGeneratedCommandsMemoryRequirementsInfoNV* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetGeneratedCommandsMemoryRequirementsNV(device, pInfo,
	    pMemoryRequirements);
}

VkResult VKAPI_CALL
vkGetGpaDeviceClockInfoAMD(VkDevice device, VkGpaDeviceGetClockInfoAMD* pInfo)
{
	return DEVICE(device)->GetGpaDeviceClockInfoAMD(device, pInfo);
}

VkResult VKAPI_CALL
vkGetGpaSessionResultsAMD(VkDevice device, VkGpaSessionAMD gpaSession, uint32_t
    sampleID, size_t* pSizeInBytes, void* pData)
{
	return DEVICE(device)->GetGpaSessionResultsAMD(device, gpaSession, sampleID,
	    pSizeInBytes, pData);
}

VkResult VKAPI_CALL
vkGetGpaSessionStatusAMD(VkDevice device, VkGpaSessionAMD gpaSession)
{
	return DEVICE(device)->GetGpaSessionStatusAMD(device, gpaSession);
}

VkResult VKAPI_CALL
vkGetImageDrmFormatModifierPropertiesEXT(VkDevice device, VkImage image,
    VkImageDrmFormatModifierPropertiesEXT* pProperties)
{
	return DEVICE(device)->GetImageDrmFormatModifierPropertiesEXT(device, image,
	    pProperties);
}

SHOWN void VKAPI_CALL
vkGetImageMemoryRequirements(VkDevice device, VkImage image,
    VkMemoryRequirements* pMemoryRequirements)
{
	DEVICE(device)->GetImageMemoryRequirements(device, image,
	    pMemoryRequirements);
}

SHOWN void VKAPI_CALL
vkGetImageMemoryRequirements2(VkDevice device, const
    VkImageMemoryRequirementsInfo2* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetImageMemoryRequirements2(device, pInfo,
	    pMemoryRequirements);
}

void VKAPI_CALL
vkGetImageMemoryRequirements2KHR(VkDevice device, const
    VkImageMemoryRequirementsInfo2* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetImageMemoryRequirements2KHR(device, pInfo,
	    pMemoryRequirements);
}

VkResult VKAPI_CALL
vkGetImageOpaqueCaptureDataEXT(VkDevice device, uint32_t imageCount, const
    VkImage* pImages, VkHostAddressRangeEXT* pDatas)
{
	return DEVICE(device)->GetImageOpaqueCaptureDataEXT(device, imageCount,
	    pImages, pDatas);
}

VkResult VKAPI_CALL
vkGetImageOpaqueCaptureDescriptorDataEXT(VkDevice device, const
    VkImageCaptureDescriptorDataInfoEXT* pInfo, void* pData)
{
	return DEVICE(device)->GetImageOpaqueCaptureDescriptorDataEXT(device, pInfo,
	    pData);
}

SHOWN void VKAPI_CALL
vkGetImageSparseMemoryRequirements(VkDevice device, VkImage image, uint32_t*
    pSparseMemoryRequirementCount, VkSparseImageMemoryRequirements*
    pSparseMemoryRequirements)
{
	DEVICE(device)->GetImageSparseMemoryRequirements(device, image,
	    pSparseMemoryRequirementCount, pSparseMemoryRequirements);
}

SHOWN void VKAPI_CALL
vkGetImageSparseMemoryRequirements2(VkDevice device, const
    VkImageSparseMemoryRequirementsInfo2* pInfo, uint32_t*
    pSparseMemoryRequirementCount, VkSparseImageMemoryRequirements2*
    pSparseMemoryRequirements)
{
	DEVICE(device)->GetImageSparseMemoryRequirements2(device, pInfo,
	    pSparseMemoryRequirementCount, pSparseMemoryRequirements);
}

void VKAPI_CALL
vkGetImageSparseMemoryRequirements2KHR(VkDevice device, const
    VkImageSparseMemoryRequirementsInfo2* pInfo, uint32_t*
    pSparseMemoryRequirementCount, VkSparseImageMemoryRequirements2*
    pSparseMemoryRequirements)
{
	DEVICE(device)->GetImageSparseMemoryRequirements2KHR(device, pInfo,
	    pSparseMemoryRequirementCount, pSparseMemoryRequirements);
}

SHOWN void VKAPI_CALL
vkGetImageSubresourceLayout(VkDevice device, VkImage image, const
    VkImageSubresource* pSubresource, VkSubresourceLayout* pLayout)
{
	DEVICE(device)->GetImageSubresourceLayout(device, image, pSubresource,
	    pLayout);
}

SHOWN void VKAPI_CALL
vkGetImageSubresourceLayout2(VkDevice device, VkImage image, const
    VkImageSubresource2* pSubresource, VkSubresourceLayout2* pLayout)
{
	DEVICE(device)->GetImageSubresourceLayout2(device, image, pSubresource,
	    pLayout);
}

void VKAPI_CALL
vkGetImageSubresourceLayout2EXT(VkDevice device, VkImage image, const
    VkImageSubresource2* pSubresource, VkSubresourceLayout2* pLayout)
{
	DEVICE(device)->GetImageSubresourceLayout2EXT(device, image, pSubresource,
	    pLayout);
}

void VKAPI_CALL
vkGetImageSubresourceLayout2KHR(VkDevice device, VkImage image, const
    VkImageSubresource2* pSubresource, VkSubresourceLayout2* pLayout)
{
	DEVICE(device)->GetImageSubresourceLayout2KHR(device, image, pSubresource,
	    pLayout);
}

VkResult VKAPI_CALL
vkGetImageViewAddressNVX(VkDevice device, VkImageView imageView,
    VkImageViewAddressPropertiesNVX* pProperties)
{
	return DEVICE(device)->GetImageViewAddressNVX(device, imageView,
	    pProperties);
}

uint64_t VKAPI_CALL
vkGetImageViewHandle64NVX(VkDevice device, const VkImageViewHandleInfoNVX*
    pInfo)
{
	return DEVICE(device)->GetImageViewHandle64NVX(device, pInfo);
}

uint32_t VKAPI_CALL
vkGetImageViewHandleNVX(VkDevice device, const VkImageViewHandleInfoNVX* pInfo)
{
	return DEVICE(device)->GetImageViewHandleNVX(device, pInfo);
}

VkResult VKAPI_CALL
vkGetImageViewOpaqueCaptureDescriptorDataEXT(VkDevice device, const
    VkImageViewCaptureDescriptorDataInfoEXT* pInfo, void* pData)
{
	return DEVICE(device)->GetImageViewOpaqueCaptureDescriptorDataEXT(device,
	    pInfo, pData);
}

void VKAPI_CALL
vkGetLatencyTimingsLegacyNV(VkDevice device, void* pTimings)
{
	DEVICE(device)->GetLatencyTimingsLegacyNV(device, pTimings);
}

void VKAPI_CALL
vkGetLatencyTimingsNV(VkDevice device, VkSwapchainKHR swapchain,
    VkGetLatencyMarkerInfoNV* pLatencyMarkerInfo)
{
	DEVICE(device)->GetLatencyTimingsNV(device, swapchain,
	    pLatencyMarkerInfo);
}

VkResult VKAPI_CALL
vkGetMemoryFdKHR(VkDevice device, const VkMemoryGetFdInfoKHR* pGetFdInfo, int*
    pFd)
{
	return DEVICE(device)->GetMemoryFdKHR(device, pGetFdInfo, pFd);
}

VkResult VKAPI_CALL
vkGetMemoryFdPropertiesKHR(VkDevice device, VkExternalMemoryHandleTypeFlagBits
    handleType, int fd, VkMemoryFdPropertiesKHR* pMemoryFdProperties)
{
	return DEVICE(device)->GetMemoryFdPropertiesKHR(device, handleType, fd,
	    pMemoryFdProperties);
}

VkResult VKAPI_CALL
vkGetMemoryHostPointerPropertiesEXT(VkDevice device,
    VkExternalMemoryHandleTypeFlagBits handleType, const void* pHostPointer,
    VkMemoryHostPointerPropertiesEXT* pMemoryHostPointerProperties)
{
	return DEVICE(device)->GetMemoryHostPointerPropertiesEXT(device, handleType,
	    pHostPointer, pMemoryHostPointerProperties);
}

VkResult VKAPI_CALL
vkGetMemoryRemoteAddressNV(VkDevice device, const
    VkMemoryGetRemoteAddressInfoNV* pMemoryGetRemoteAddressInfo,
    VkRemoteAddressNV* pAddress)
{
	return DEVICE(device)->GetMemoryRemoteAddressNV(device,
	    pMemoryGetRemoteAddressInfo, pAddress);
}

void VKAPI_CALL
vkGetMicromapBuildSizesEXT(VkDevice device, VkAccelerationStructureBuildTypeKHR
    buildType, const VkMicromapBuildInfoEXT* pBuildInfo,
    VkMicromapBuildSizesInfoEXT* pSizeInfo)
{
	DEVICE(device)->GetMicromapBuildSizesEXT(device, buildType, pBuildInfo,
	    pSizeInfo);
}

void VKAPI_CALL
vkGetPartitionedAccelerationStructuresBuildSizesNV(VkDevice device, const
    VkPartitionedAccelerationStructureInstancesInputNV* pInfo,
    VkAccelerationStructureBuildSizesInfoKHR* pSizeInfo)
{
	DEVICE(device)->GetPartitionedAccelerationStructuresBuildSizesNV(device,
	    pInfo, pSizeInfo);
}

VkResult VKAPI_CALL
vkGetPastPresentationTimingEXT(VkDevice device, const
    VkPastPresentationTimingInfoEXT* pPastPresentationTimingInfo,
    VkPastPresentationTimingPropertiesEXT* pPastPresentationTimingProperties)
{
	return DEVICE(device)->GetPastPresentationTimingEXT(device,
	    pPastPresentationTimingInfo, pPastPresentationTimingProperties);
}

VkResult VKAPI_CALL
vkGetPastPresentationTimingGOOGLE(VkDevice device, VkSwapchainKHR swapchain,
    uint32_t* pPresentationTimingCount, VkPastPresentationTimingGOOGLE*
    pPresentationTimings)
{
	return DEVICE(device)->GetPastPresentationTimingGOOGLE(device, swapchain,
	    pPresentationTimingCount, pPresentationTimings);
}

VkResult VKAPI_CALL
vkGetPerformanceParameterINTEL(VkDevice device, VkPerformanceParameterTypeINTEL
    parameter, VkPerformanceValueINTEL* pValue)
{
	return DEVICE(device)->GetPerformanceParameterINTEL(device, parameter,
	    pValue);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCalibrateableTimeDomainsEXT(VkPhysicalDevice physicalDevice,
    uint32_t* pTimeDomainCount, VkTimeDomainKHR* pTimeDomains)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCalibrateableTimeDomainsEXT(PHYSICAL(physicalDevice)->real, pTimeDomainCount, pTimeDomains);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCalibrateableTimeDomainsKHR(VkPhysicalDevice physicalDevice,
    uint32_t* pTimeDomainCount, VkTimeDomainKHR* pTimeDomains)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCalibrateableTimeDomainsKHR(PHYSICAL(physicalDevice)->real, pTimeDomainCount, pTimeDomains);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCooperativeMatrixFlexibleDimensionsPropertiesNV(VkPhysicalDevice physicalDevice, uint32_t* pPropertyCount, VkCooperativeMatrixFlexibleDimensionsPropertiesNV* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCooperativeMatrixFlexibleDimensionsPropertiesNV(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCooperativeMatrixProperties2EXT(VkPhysicalDevice
    physicalDevice, const VkPhysicalDeviceCooperativeMatrixInfo2EXT*
    pCooperativeMatrixInfo, uint32_t* pPropertyCount,
    VkCooperativeMatrixProperties2EXT* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCooperativeMatrixProperties2EXT(PHYSICAL(physicalDevice)->real, pCooperativeMatrixInfo, pPropertyCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCooperativeMatrixPropertiesKHR(VkPhysicalDevice
    physicalDevice, uint32_t* pPropertyCount, VkCooperativeMatrixPropertiesKHR*
    pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCooperativeMatrixPropertiesKHR(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCooperativeMatrixPropertiesNV(VkPhysicalDevice
    physicalDevice, uint32_t* pPropertyCount, VkCooperativeMatrixPropertiesNV*
    pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCooperativeMatrixPropertiesNV(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCooperativeVectorPropertiesEXT(VkPhysicalDevice
    physicalDevice, uint32_t* pPropertyCount, VkCooperativeVectorPropertiesEXT*
    pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCooperativeVectorPropertiesEXT(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceCooperativeVectorPropertiesNV(VkPhysicalDevice
    physicalDevice, uint32_t* pPropertyCount, VkCooperativeVectorPropertiesEXT*
    pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceCooperativeVectorPropertiesNV(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

VkDeviceSize VKAPI_CALL
vkGetPhysicalDeviceDescriptorSizeEXT(VkPhysicalDevice physicalDevice,
    VkDescriptorType descriptorType)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceDescriptorSizeEXT(PHYSICAL(physicalDevice)->real, descriptorType);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceDisplayPlaneProperties2KHR(VkPhysicalDevice physicalDevice,
    uint32_t* pPropertyCount, VkDisplayPlaneProperties2KHR* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceDisplayPlaneProperties2KHR(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceDisplayPlanePropertiesKHR(VkPhysicalDevice physicalDevice,
    uint32_t* pPropertyCount, VkDisplayPlanePropertiesKHR* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceDisplayPlanePropertiesKHR(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceDisplayProperties2KHR(VkPhysicalDevice physicalDevice,
    uint32_t* pPropertyCount, VkDisplayProperties2KHR* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceDisplayProperties2KHR(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceDisplayPropertiesKHR(VkPhysicalDevice physicalDevice,
    uint32_t* pPropertyCount, VkDisplayPropertiesKHR* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceDisplayPropertiesKHR(PHYSICAL(physicalDevice)->real, pPropertyCount, pProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceExternalBufferProperties(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceExternalBufferInfo* pExternalBufferInfo,
    VkExternalBufferProperties* pExternalBufferProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalBufferProperties(PHYSICAL(physicalDevice)->real, pExternalBufferInfo, pExternalBufferProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceExternalBufferPropertiesKHR(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceExternalBufferInfo* pExternalBufferInfo,
    VkExternalBufferProperties* pExternalBufferProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalBufferPropertiesKHR(PHYSICAL(physicalDevice)->real, pExternalBufferInfo, pExternalBufferProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceExternalFenceProperties(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceExternalFenceInfo* pExternalFenceInfo,
    VkExternalFenceProperties* pExternalFenceProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalFenceProperties(PHYSICAL(physicalDevice)->real, pExternalFenceInfo, pExternalFenceProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceExternalFencePropertiesKHR(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceExternalFenceInfo* pExternalFenceInfo,
    VkExternalFenceProperties* pExternalFenceProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalFencePropertiesKHR(PHYSICAL(physicalDevice)->real, pExternalFenceInfo, pExternalFenceProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceExternalImageFormatPropertiesNV(VkPhysicalDevice
    physicalDevice, VkFormat format, VkImageType type, VkImageTiling tiling,
    VkImageUsageFlags usage, VkImageCreateFlags flags,
    VkExternalMemoryHandleTypeFlagsNV externalHandleType,
    VkExternalImageFormatPropertiesNV* pExternalImageFormatProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalImageFormatPropertiesNV(PHYSICAL(physicalDevice)->real, format, type, tiling, usage, flags, externalHandleType, pExternalImageFormatProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceExternalSemaphoreProperties(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceExternalSemaphoreInfo* pExternalSemaphoreInfo,
    VkExternalSemaphoreProperties* pExternalSemaphoreProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalSemaphoreProperties(PHYSICAL(physicalDevice)->real, pExternalSemaphoreInfo, pExternalSemaphoreProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceExternalSemaphorePropertiesKHR(VkPhysicalDevice
    physicalDevice, const VkPhysicalDeviceExternalSemaphoreInfo*
    pExternalSemaphoreInfo, VkExternalSemaphoreProperties*
    pExternalSemaphoreProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalSemaphorePropertiesKHR(PHYSICAL(physicalDevice)->real, pExternalSemaphoreInfo, pExternalSemaphoreProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceExternalTensorPropertiesARM(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceExternalTensorInfoARM* pExternalTensorInfo,
    VkExternalTensorPropertiesARM* pExternalTensorProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceExternalTensorPropertiesARM(PHYSICAL(physicalDevice)->real, pExternalTensorInfo, pExternalTensorProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceFeatures(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceFeatures* pFeatures)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFeatures(PHYSICAL(physicalDevice)->real, pFeatures);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceFeatures2(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceFeatures2* pFeatures)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFeatures2(PHYSICAL(physicalDevice)->real, pFeatures);
}

void VKAPI_CALL
vkGetPhysicalDeviceFeatures2KHR(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceFeatures2* pFeatures)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFeatures2KHR(PHYSICAL(physicalDevice)->real, pFeatures);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceFormatProperties(VkPhysicalDevice physicalDevice, VkFormat
    format, VkFormatProperties* pFormatProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFormatProperties(PHYSICAL(physicalDevice)->real, format, pFormatProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceFormatProperties2(VkPhysicalDevice physicalDevice, VkFormat
    format, VkFormatProperties2* pFormatProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFormatProperties2(PHYSICAL(physicalDevice)->real, format, pFormatProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceFormatProperties2KHR(VkPhysicalDevice physicalDevice,
    VkFormat format, VkFormatProperties2* pFormatProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFormatProperties2KHR(PHYSICAL(physicalDevice)->real, format, pFormatProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceFragmentShadingRatesKHR(VkPhysicalDevice physicalDevice,
    uint32_t* pFragmentShadingRateCount,
    VkPhysicalDeviceFragmentShadingRateKHR* pFragmentShadingRates)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceFragmentShadingRatesKHR(PHYSICAL(physicalDevice)->real, pFragmentShadingRateCount, pFragmentShadingRates);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceImageFormatProperties(VkPhysicalDevice physicalDevice,
    VkFormat format, VkImageType type, VkImageTiling tiling, VkImageUsageFlags
    usage, VkImageCreateFlags flags, VkImageFormatProperties*
    pImageFormatProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceImageFormatProperties(PHYSICAL(physicalDevice)->real, format, type, tiling, usage, flags, pImageFormatProperties);
}

SHOWN VkResult VKAPI_CALL
vkGetPhysicalDeviceImageFormatProperties2(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceImageFormatInfo2* pImageFormatInfo,
    VkImageFormatProperties2* pImageFormatProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceImageFormatProperties2(PHYSICAL(physicalDevice)->real, pImageFormatInfo, pImageFormatProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceImageFormatProperties2KHR(VkPhysicalDevice physicalDevice,
    const VkPhysicalDeviceImageFormatInfo2* pImageFormatInfo,
    VkImageFormatProperties2* pImageFormatProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceImageFormatProperties2KHR(PHYSICAL(physicalDevice)->real, pImageFormatInfo, pImageFormatProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceInternalHandleNV(VkPhysicalDevice physicalDevice,
    VkInternalHandleNV* pHandle)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceInternalHandleNV(PHYSICAL(physicalDevice)->real, pHandle);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceMemoryProperties* pMemoryProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceMemoryProperties(PHYSICAL(physicalDevice)->real, pMemoryProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceMemoryProperties2(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceMemoryProperties2* pMemoryProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceMemoryProperties2(PHYSICAL(physicalDevice)->real, pMemoryProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceMemoryProperties2KHR(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceMemoryProperties2* pMemoryProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceMemoryProperties2KHR(PHYSICAL(physicalDevice)->real, pMemoryProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceMultisamplePropertiesEXT(VkPhysicalDevice physicalDevice,
    VkSampleCountFlagBits samples, VkMultisamplePropertiesEXT*
    pMultisampleProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceMultisamplePropertiesEXT(PHYSICAL(physicalDevice)->real, samples, pMultisampleProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceOpticalFlowImageFormatsNV(VkPhysicalDevice physicalDevice,
    const VkOpticalFlowImageFormatInfoNV* pOpticalFlowImageFormatInfo,
    uint32_t* pFormatCount, VkOpticalFlowImageFormatPropertiesNV*
    pImageFormatProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceOpticalFlowImageFormatsNV(PHYSICAL(physicalDevice)->real, pOpticalFlowImageFormatInfo, pFormatCount, pImageFormatProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceProperties(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceProperties* pProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceProperties(PHYSICAL(physicalDevice)->real, pProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceProperties2(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceProperties2* pProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceProperties2(PHYSICAL(physicalDevice)->real, pProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceProperties2KHR(VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceProperties2* pProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceProperties2KHR(PHYSICAL(physicalDevice)->real, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyDataGraphEngineOperationPropertiesARM(VkPhysicalDevice physicalDevice, uint32_t queueFamilyIndex, const VkQueueFamilyDataGraphPropertiesARM* pQueueFamilyDataGraphProperties, VkBaseOutStructure* pProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyDataGraphEngineOperationPropertiesARM(PHYSICAL(physicalDevice)->real, queueFamilyIndex, pQueueFamilyDataGraphProperties, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyDataGraphOpticalFlowImageFormatsARM(VkPhysicalDevice physicalDevice, uint32_t queueFamilyIndex, const VkQueueFamilyDataGraphPropertiesARM* pQueueFamilyDataGraphProperties, const VkDataGraphOpticalFlowImageFormatInfoARM* pOpticalFlowImageFormatInfo, uint32_t* pFormatCount, VkDataGraphOpticalFlowImageFormatPropertiesARM* pImageFormatProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyDataGraphOpticalFlowImageFormatsARM(PHYSICAL(physicalDevice)->real, queueFamilyIndex, pQueueFamilyDataGraphProperties, pOpticalFlowImageFormatInfo, pFormatCount, pImageFormatProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyDataGraphProcessingEnginePropertiesARM(VkPhysicalDevice physicalDevice, const VkPhysicalDeviceQueueFamilyDataGraphProcessingEngineInfoARM* pQueueFamilyDataGraphProcessingEngineInfo, VkQueueFamilyDataGraphProcessingEnginePropertiesARM* pQueueFamilyDataGraphProcessingEngineProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyDataGraphProcessingEnginePropertiesARM(PHYSICAL(physicalDevice)->real, pQueueFamilyDataGraphProcessingEngineInfo, pQueueFamilyDataGraphProcessingEngineProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyDataGraphPropertiesARM(VkPhysicalDevice
    physicalDevice, uint32_t queueFamilyIndex, uint32_t*
    pQueueFamilyDataGraphPropertyCount, VkQueueFamilyDataGraphPropertiesARM*
    pQueueFamilyDataGraphProperties)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyDataGraphPropertiesARM(PHYSICAL(physicalDevice)->real, queueFamilyIndex, pQueueFamilyDataGraphPropertyCount, pQueueFamilyDataGraphProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyPerformanceQueryPassesKHR(VkPhysicalDevice
    physicalDevice, const VkQueryPoolPerformanceCreateInfoKHR*
    pPerformanceQueryCreateInfo, uint32_t* pNumPasses)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyPerformanceQueryPassesKHR(PHYSICAL(physicalDevice)->real, pPerformanceQueryCreateInfo, pNumPasses);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice physicalDevice,
    uint32_t* pQueueFamilyPropertyCount, VkQueueFamilyProperties*
    pQueueFamilyProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyProperties(PHYSICAL(physicalDevice)->real, pQueueFamilyPropertyCount, pQueueFamilyProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyProperties2(VkPhysicalDevice physicalDevice,
    uint32_t* pQueueFamilyPropertyCount, VkQueueFamilyProperties2*
    pQueueFamilyProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyProperties2(PHYSICAL(physicalDevice)->real, pQueueFamilyPropertyCount, pQueueFamilyProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceQueueFamilyProperties2KHR(VkPhysicalDevice physicalDevice,
    uint32_t* pQueueFamilyPropertyCount, VkQueueFamilyProperties2*
    pQueueFamilyProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceQueueFamilyProperties2KHR(PHYSICAL(physicalDevice)->real, pQueueFamilyPropertyCount, pQueueFamilyProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceSparseImageFormatProperties(VkPhysicalDevice physicalDevice,
    VkFormat format, VkImageType type, VkSampleCountFlagBits samples,
    VkImageUsageFlags usage, VkImageTiling tiling, uint32_t* pPropertyCount,
    VkSparseImageFormatProperties* pProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceSparseImageFormatProperties(PHYSICAL(physicalDevice)->real, format, type, samples, usage, tiling, pPropertyCount, pProperties);
}

SHOWN void VKAPI_CALL
vkGetPhysicalDeviceSparseImageFormatProperties2(VkPhysicalDevice
    physicalDevice, const VkPhysicalDeviceSparseImageFormatInfo2* pFormatInfo,
    uint32_t* pPropertyCount, VkSparseImageFormatProperties2* pProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceSparseImageFormatProperties2(PHYSICAL(physicalDevice)->real, pFormatInfo, pPropertyCount, pProperties);
}

void VKAPI_CALL
vkGetPhysicalDeviceSparseImageFormatProperties2KHR(VkPhysicalDevice
    physicalDevice, const VkPhysicalDeviceSparseImageFormatInfo2* pFormatInfo,
    uint32_t* pPropertyCount, VkSparseImageFormatProperties2* pProperties)
{
	PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceSparseImageFormatProperties2KHR(PHYSICAL(physicalDevice)->real, pFormatInfo, pPropertyCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceSupportedFramebufferMixedSamplesCombinationsNV(VkPhysicalDevice physicalDevice, uint32_t* pCombinationCount, VkFramebufferMixedSamplesCombinationNV* pCombinations)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceSupportedFramebufferMixedSamplesCombinationsNV(PHYSICAL(physicalDevice)->real, pCombinationCount, pCombinations);
}

VkResult VKAPI_CALL
vkGetPhysicalDeviceToolPropertiesEXT(VkPhysicalDevice physicalDevice, uint32_t*
    pToolCount, VkPhysicalDeviceToolProperties* pToolProperties)
{
	return vkGetPhysicalDeviceToolProperties(physicalDevice, pToolCount,
	    pToolProperties);
}

SHOWN VkBool32 VKAPI_CALL
vkGetPhysicalDeviceWaylandPresentationSupportKHR(VkPhysicalDevice
    physicalDevice, uint32_t queueFamilyIndex, struct wl_display* display)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceWaylandPresentationSupportKHR(PHYSICAL(physicalDevice)->real, queueFamilyIndex, display);
}

SHOWN VkBool32 VKAPI_CALL
vkGetPhysicalDeviceXcbPresentationSupportKHR(VkPhysicalDevice physicalDevice,
    uint32_t queueFamilyIndex, xcb_connection_t* connection, xcb_visualid_t
    visual_id)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceXcbPresentationSupportKHR(PHYSICAL(physicalDevice)->real, queueFamilyIndex, connection, visual_id);
}

SHOWN VkBool32 VKAPI_CALL
vkGetPhysicalDeviceXlibPresentationSupportKHR(VkPhysicalDevice physicalDevice,
    uint32_t queueFamilyIndex, Display* dpy, VisualID visualID)
{
	return PHYSICAL(physicalDevice)->calls->GetPhysicalDeviceXlibPresentationSupportKHR(PHYSICAL(physicalDevice)->real, queueFamilyIndex, dpy, visualID);
}

VkResult VKAPI_CALL
vkGetPipelineBinaryDataKHR(VkDevice device, const VkPipelineBinaryDataInfoKHR*
    pInfo, VkPipelineBinaryKeyKHR* pPipelineBinaryKey, size_t*
    pPipelineBinaryDataSize, void* pPipelineBinaryData)
{
	return DEVICE(device)->GetPipelineBinaryDataKHR(device, pInfo,
	    pPipelineBinaryKey, pPipelineBinaryDataSize, pPipelineBinaryData);
}

SHOWN VkResult VKAPI_CALL
vkGetPipelineCacheData(VkDevice device, VkPipelineCache pipelineCache, size_t*
    pDataSize, void* pData)
{
	return DEVICE(device)->GetPipelineCacheData(device, pipelineCache, pDataSize,
	    pData);
}

VkResult VKAPI_CALL
vkGetPipelineExecutableInternalRepresentationsKHR(VkDevice device, const
    VkPipelineExecutableInfoKHR* pExecutableInfo, uint32_t*
    pInternalRepresentationCount,
    VkPipelineExecutableInternalRepresentationKHR* pInternalRepresentations)
{
	return DEVICE(device)->GetPipelineExecutableInternalRepresentationsKHR(device,
	    pExecutableInfo, pInternalRepresentationCount,
	    pInternalRepresentations);
}

VkResult VKAPI_CALL
vkGetPipelineExecutablePropertiesKHR(VkDevice device, const VkPipelineInfoKHR*
    pPipelineInfo, uint32_t* pExecutableCount,
    VkPipelineExecutablePropertiesKHR* pProperties)
{
	return DEVICE(device)->GetPipelineExecutablePropertiesKHR(device,
	    pPipelineInfo, pExecutableCount, pProperties);
}

VkResult VKAPI_CALL
vkGetPipelineExecutableStatisticsKHR(VkDevice device, const
    VkPipelineExecutableInfoKHR* pExecutableInfo, uint32_t* pStatisticCount,
    VkPipelineExecutableStatisticKHR* pStatistics)
{
	return DEVICE(device)->GetPipelineExecutableStatisticsKHR(device,
	    pExecutableInfo, pStatisticCount, pStatistics);
}

VkDeviceAddress VKAPI_CALL
vkGetPipelineIndirectDeviceAddressNV(VkDevice device, const
    VkPipelineIndirectDeviceAddressInfoNV* pInfo)
{
	return DEVICE(device)->GetPipelineIndirectDeviceAddressNV(device,
	    pInfo);
}

void VKAPI_CALL
vkGetPipelineIndirectMemoryRequirementsNV(VkDevice device, const
    VkComputePipelineCreateInfo* pCreateInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetPipelineIndirectMemoryRequirementsNV(device, pCreateInfo,
	    pMemoryRequirements);
}

VkResult VKAPI_CALL
vkGetPipelineKeyKHR(VkDevice device, const VkPipelineCreateInfoKHR*
    pPipelineCreateInfo, VkPipelineBinaryKeyKHR* pPipelineKey)
{
	return DEVICE(device)->GetPipelineKeyKHR(device, pPipelineCreateInfo,
	    pPipelineKey);
}

VkResult VKAPI_CALL
vkGetPipelinePropertiesEXT(VkDevice device, const VkPipelineInfoKHR*
    pPipelineInfo, VkBaseOutStructure* pPipelineProperties)
{
	return DEVICE(device)->GetPipelinePropertiesEXT(device, pPipelineInfo,
	    pPipelineProperties);
}

SHOWN void VKAPI_CALL
vkGetPrivateData(VkDevice device, VkObjectType objectType, uint64_t
    objectHandle, VkPrivateDataSlot privateDataSlot, uint64_t* pData)
{
	DEVICE(device)->GetPrivateData(device, objectType, objectHandle,
	    privateDataSlot, pData);
}

void VKAPI_CALL
vkGetPrivateDataEXT(VkDevice device, VkObjectType objectType, uint64_t
    objectHandle, VkPrivateDataSlot privateDataSlot, uint64_t* pData)
{
	DEVICE(device)->GetPrivateDataEXT(device, objectType, objectHandle,
	    privateDataSlot, pData);
}

SHOWN VkResult VKAPI_CALL
vkGetQueryPoolResults(VkDevice device, VkQueryPool queryPool, uint32_t
    firstQuery, uint32_t queryCount, size_t dataSize, void* pData, VkDeviceSize
    stride, VkQueryResultFlags flags)
{
	return DEVICE(device)->GetQueryPoolResults(device, queryPool, firstQuery,
	    queryCount, dataSize, pData, stride, flags);
}

void VKAPI_CALL
vkGetQueueCheckpointData2NV(VkQueue queue, uint32_t* pCheckpointDataCount,
    VkCheckpointData2NV* pCheckpointData)
{
	DEVICE(queue)->GetQueueCheckpointData2NV(queue, pCheckpointDataCount,
	    pCheckpointData);
}

void VKAPI_CALL
vkGetQueueCheckpointDataNV(VkQueue queue, uint32_t* pCheckpointDataCount,
    VkCheckpointDataNV* pCheckpointData)
{
	DEVICE(queue)->GetQueueCheckpointDataNV(queue, pCheckpointDataCount,
	    pCheckpointData);
}

void VKAPI_CALL
vkGetQueueInternalHandleNV(VkQueue queue, VkInternalHandleNV* pHandle)
{
	DEVICE(queue)->GetQueueInternalHandleNV(queue, pHandle);
}

VkResult VKAPI_CALL
vkGetRandROutputDisplayEXT(VkPhysicalDevice physicalDevice, Display* dpy,
    RROutput rrOutput, VkDisplayKHR* pDisplay)
{
	return PHYSICAL(physicalDevice)->calls->GetRandROutputDisplayEXT(PHYSICAL(physicalDevice)->real, dpy, rrOutput, pDisplay);
}

VkResult VKAPI_CALL
vkGetRayTracingCaptureReplayShaderGroupHandlesKHR(VkDevice device, VkPipeline
    pipeline, uint32_t firstGroup, uint32_t groupCount, size_t dataSize, void*
    pData)
{
	return DEVICE(device)->GetRayTracingCaptureReplayShaderGroupHandlesKHR(device,
	    pipeline, firstGroup, groupCount, dataSize, pData);
}

VkResult VKAPI_CALL
vkGetRayTracingShaderGroupHandlesKHR(VkDevice device, VkPipeline pipeline,
    uint32_t firstGroup, uint32_t groupCount, size_t dataSize, void* pData)
{
	return DEVICE(device)->GetRayTracingShaderGroupHandlesKHR(device, pipeline,
	    firstGroup, groupCount, dataSize, pData);
}

VkResult VKAPI_CALL
vkGetRayTracingShaderGroupHandlesNV(VkDevice device, VkPipeline pipeline,
    uint32_t firstGroup, uint32_t groupCount, size_t dataSize, void* pData)
{
	return DEVICE(device)->GetRayTracingShaderGroupHandlesNV(device, pipeline,
	    firstGroup, groupCount, dataSize, pData);
}

VkDeviceSize VKAPI_CALL
vkGetRayTracingShaderGroupStackSizeKHR(VkDevice device, VkPipeline pipeline,
    uint32_t group, VkShaderGroupShaderKHR groupShader)
{
	return DEVICE(device)->GetRayTracingShaderGroupStackSizeKHR(device, pipeline,
	    group, groupShader);
}

VkResult VKAPI_CALL
vkGetRefreshCycleDurationGOOGLE(VkDevice device, VkSwapchainKHR swapchain,
    VkRefreshCycleDurationGOOGLE* pDisplayTimingProperties)
{
	return DEVICE(device)->GetRefreshCycleDurationGOOGLE(device, swapchain,
	    pDisplayTimingProperties);
}

SHOWN void VKAPI_CALL
vkGetRenderAreaGranularity(VkDevice device, VkRenderPass renderPass,
    VkExtent2D* pGranularity)
{
	DEVICE(device)->GetRenderAreaGranularity(device, renderPass,
	    pGranularity);
}

SHOWN void VKAPI_CALL
vkGetRenderingAreaGranularity(VkDevice device, const VkRenderingAreaInfo*
    pRenderingAreaInfo, VkExtent2D* pGranularity)
{
	DEVICE(device)->GetRenderingAreaGranularity(device, pRenderingAreaInfo,
	    pGranularity);
}

void VKAPI_CALL
vkGetRenderingAreaGranularityKHR(VkDevice device, const VkRenderingAreaInfo*
    pRenderingAreaInfo, VkExtent2D* pGranularity)
{
	DEVICE(device)->GetRenderingAreaGranularityKHR(device, pRenderingAreaInfo,
	    pGranularity);
}

VkResult VKAPI_CALL
vkGetSamplerOpaqueCaptureDescriptorDataEXT(VkDevice device, const
    VkSamplerCaptureDescriptorDataInfoEXT* pInfo, void* pData)
{
	return DEVICE(device)->GetSamplerOpaqueCaptureDescriptorDataEXT(device, pInfo,
	    pData);
}

SHOWN VkResult VKAPI_CALL
vkGetSemaphoreCounterValue(VkDevice device, VkSemaphore semaphore, uint64_t*
    pValue)
{
	return DEVICE(device)->GetSemaphoreCounterValue(device, semaphore,
	    pValue);
}

VkResult VKAPI_CALL
vkGetSemaphoreCounterValueKHR(VkDevice device, VkSemaphore semaphore, uint64_t*
    pValue)
{
	return DEVICE(device)->GetSemaphoreCounterValueKHR(device, semaphore,
	    pValue);
}

VkResult VKAPI_CALL
vkGetSemaphoreFdKHR(VkDevice device, const VkSemaphoreGetFdInfoKHR* pGetFdInfo,
    int* pFd)
{
	return DEVICE(device)->GetSemaphoreFdKHR(device, pGetFdInfo, pFd);
}

VkResult VKAPI_CALL
vkGetShaderBinaryDataEXT(VkDevice device, VkShaderEXT shader, size_t*
    pDataSize, void* pData)
{
	return DEVICE(device)->GetShaderBinaryDataEXT(device, shader, pDataSize,
	    pData);
}

VkResult VKAPI_CALL
vkGetShaderInfoAMD(VkDevice device, VkPipeline pipeline, VkShaderStageFlagBits
    shaderStage, VkShaderInfoTypeAMD infoType, size_t* pInfoSize, void* pInfo)
{
	return DEVICE(device)->GetShaderInfoAMD(device, pipeline, shaderStage,
	    infoType, pInfoSize, pInfo);
}

VkResult VKAPI_CALL
vkGetShaderInstrumentationValuesARM(VkDevice device, VkShaderInstrumentationARM
    instrumentation, uint32_t* pMetricBlockCount, void* pMetricValues,
    VkShaderInstrumentationValuesFlagsARM flags)
{
	return DEVICE(device)->GetShaderInstrumentationValuesARM(device,
	    instrumentation, pMetricBlockCount, pMetricValues, flags);
}

void VKAPI_CALL
vkGetShaderModuleCreateInfoIdentifierEXT(VkDevice device, const
    VkShaderModuleCreateInfo* pCreateInfo, VkShaderModuleIdentifierEXT*
    pIdentifier)
{
	DEVICE(device)->GetShaderModuleCreateInfoIdentifierEXT(device, pCreateInfo,
	    pIdentifier);
}

void VKAPI_CALL
vkGetShaderModuleIdentifierEXT(VkDevice device, VkShaderModule shaderModule,
    VkShaderModuleIdentifierEXT* pIdentifier)
{
	DEVICE(device)->GetShaderModuleIdentifierEXT(device, shaderModule,
	    pIdentifier);
}

void VKAPI_CALL
vkGetSleepStatusLegacyNV(VkDevice device, VkBool32* pLowLatencyMode)
{
	DEVICE(device)->GetSleepStatusLegacyNV(device, pLowLatencyMode);
}

VkResult VKAPI_CALL
vkGetSwapchainCounterEXT(VkDevice device, VkSwapchainKHR swapchain,
    VkSurfaceCounterFlagBitsEXT counter, uint64_t* pCounterValue)
{
	return DEVICE(device)->GetSwapchainCounterEXT(device, swapchain, counter,
	    pCounterValue);
}

SHOWN VkResult VKAPI_CALL
vkGetSwapchainImagesKHR(VkDevice device, VkSwapchainKHR swapchain, uint32_t*
    pSwapchainImageCount, VkImage* pSwapchainImages)
{
	return DEVICE(device)->GetSwapchainImagesKHR(device, swapchain,
	    pSwapchainImageCount, pSwapchainImages);
}

VkResult VKAPI_CALL
vkGetSwapchainStatusKHR(VkDevice device, VkSwapchainKHR swapchain)
{
	return DEVICE(device)->GetSwapchainStatusKHR(device, swapchain);
}

VkResult VKAPI_CALL
vkGetSwapchainTimeDomainPropertiesEXT(VkDevice device, VkSwapchainKHR
    swapchain, VkSwapchainTimeDomainPropertiesEXT*
    pSwapchainTimeDomainProperties, uint64_t* pTimeDomainsCounter)
{
	return DEVICE(device)->GetSwapchainTimeDomainPropertiesEXT(device, swapchain,
	    pSwapchainTimeDomainProperties, pTimeDomainsCounter);
}

VkResult VKAPI_CALL
vkGetSwapchainTimingPropertiesEXT(VkDevice device, VkSwapchainKHR swapchain,
    VkSwapchainTimingPropertiesEXT* pSwapchainTimingProperties, uint64_t*
    pSwapchainTimingPropertiesCounter)
{
	return DEVICE(device)->GetSwapchainTimingPropertiesEXT(device, swapchain,
	    pSwapchainTimingProperties, pSwapchainTimingPropertiesCounter);
}

void VKAPI_CALL
vkGetTensorMemoryRequirementsARM(VkDevice device, const
    VkTensorMemoryRequirementsInfoARM* pInfo, VkMemoryRequirements2*
    pMemoryRequirements)
{
	DEVICE(device)->GetTensorMemoryRequirementsARM(device, pInfo,
	    pMemoryRequirements);
}

VkResult VKAPI_CALL
vkGetTensorOpaqueCaptureDataARM(VkDevice device, uint32_t tensorCount, const
    VkTensorARM* pTensors, VkHostAddressRangeEXT* pDatas)
{
	return DEVICE(device)->GetTensorOpaqueCaptureDataARM(device, tensorCount,
	    pTensors, pDatas);
}

VkResult VKAPI_CALL
vkGetTensorOpaqueCaptureDescriptorDataARM(VkDevice device, const
    VkTensorCaptureDescriptorDataInfoARM* pInfo, void* pData)
{
	return DEVICE(device)->GetTensorOpaqueCaptureDescriptorDataARM(device, pInfo,
	    pData);
}

VkResult VKAPI_CALL
vkGetTensorViewOpaqueCaptureDescriptorDataARM(VkDevice device, const
    VkTensorViewCaptureDescriptorDataInfoARM* pInfo, void* pData)
{
	return DEVICE(device)->GetTensorViewOpaqueCaptureDescriptorDataARM(device,
	    pInfo, pData);
}

VkResult VKAPI_CALL
vkGetValidationCacheDataEXT(VkDevice device, VkValidationCacheEXT
    validationCache, size_t* pDataSize, void* pData)
{
	return DEVICE(device)->GetValidationCacheDataEXT(device, validationCache,
	    pDataSize, pData);
}

VkResult VKAPI_CALL
vkImportFenceFdKHR(VkDevice device, const VkImportFenceFdInfoKHR*
    pImportFenceFdInfo)
{
	return DEVICE(device)->ImportFenceFdKHR(device, pImportFenceFdInfo);
}

VkResult VKAPI_CALL
vkImportSemaphoreFdKHR(VkDevice device, const VkImportSemaphoreFdInfoKHR*
    pImportSemaphoreFdInfo)
{
	return DEVICE(device)->ImportSemaphoreFdKHR(device,
	    pImportSemaphoreFdInfo);
}

VkResult VKAPI_CALL
vkInitializePerformanceApiINTEL(VkDevice device, const
    VkInitializePerformanceApiInfoINTEL* pInitializeInfo)
{
	return DEVICE(device)->InitializePerformanceApiINTEL(device,
	    pInitializeInfo);
}

SHOWN VkResult VKAPI_CALL
vkInvalidateMappedMemoryRanges(VkDevice device, uint32_t memoryRangeCount,
    const VkMappedMemoryRange* pMemoryRanges)
{
	return DEVICE(device)->InvalidateMappedMemoryRanges(device, memoryRangeCount,
	    pMemoryRanges);
}

void VKAPI_CALL
vkLatencySleepLegacyNV(VkDevice device, VkSemaphore signalSemaphore, uint64_t
    value)
{
	DEVICE(device)->LatencySleepLegacyNV(device, signalSemaphore, value);
}

VkResult VKAPI_CALL
vkLatencySleepNV(VkDevice device, VkSwapchainKHR swapchain, const
    VkLatencySleepInfoNV* pSleepInfo)
{
	return DEVICE(device)->LatencySleepNV(device, swapchain, pSleepInfo);
}

SHOWN VkResult VKAPI_CALL
vkMapMemory(VkDevice device, VkDeviceMemory memory, VkDeviceSize offset,
    VkDeviceSize size, VkMemoryMapFlags flags, void** ppData)
{
	return DEVICE(device)->MapMemory(device, memory, offset, size, flags,
	    ppData);
}

SHOWN VkResult VKAPI_CALL
vkMapMemory2(VkDevice device, const VkMemoryMapInfo* pMemoryMapInfo, void**
    ppData)
{
	return DEVICE(device)->MapMemory2(device, pMemoryMapInfo, ppData);
}

VkResult VKAPI_CALL
vkMapMemory2KHR(VkDevice device, const VkMemoryMapInfo* pMemoryMapInfo, void**
    ppData)
{
	return DEVICE(device)->MapMemory2KHR(device, pMemoryMapInfo, ppData);
}

SHOWN VkResult VKAPI_CALL
vkMergePipelineCaches(VkDevice device, VkPipelineCache dstCache, uint32_t
    srcCacheCount, const VkPipelineCache* pSrcCaches)
{
	return DEVICE(device)->MergePipelineCaches(device, dstCache, srcCacheCount,
	    pSrcCaches);
}

VkResult VKAPI_CALL
vkMergeValidationCachesEXT(VkDevice device, VkValidationCacheEXT dstCache,
    uint32_t srcCacheCount, const VkValidationCacheEXT* pSrcCaches)
{
	return DEVICE(device)->MergeValidationCachesEXT(device, dstCache,
	    srcCacheCount, pSrcCaches);
}

void VKAPI_CALL
vkQueueBeginDebugUtilsLabelEXT(VkQueue queue, const VkDebugUtilsLabelEXT*
    pLabelInfo)
{
	DEVICE(queue)->QueueBeginDebugUtilsLabelEXT(queue, pLabelInfo);
}

SHOWN VkResult VKAPI_CALL
vkQueueBindSparse(VkQueue queue, uint32_t bindInfoCount, const
    VkBindSparseInfo* pBindInfo, VkFence fence)
{
	return DEVICE(queue)->QueueBindSparse(queue, bindInfoCount, pBindInfo,
	    fence);
}

void VKAPI_CALL
vkQueueEndDebugUtilsLabelEXT(VkQueue queue)
{
	DEVICE(queue)->QueueEndDebugUtilsLabelEXT(queue);
}

void VKAPI_CALL
vkQueueInsertDebugUtilsLabelEXT(VkQueue queue, const VkDebugUtilsLabelEXT*
    pLabelInfo)
{
	DEVICE(queue)->QueueInsertDebugUtilsLabelEXT(queue, pLabelInfo);
}

void VKAPI_CALL
vkQueueNotifyOutOfBandLegacyNV(VkQueue queue, uint32_t queueType)
{
	DEVICE(queue)->QueueNotifyOutOfBandLegacyNV(queue, queueType);
}

void VKAPI_CALL
vkQueueNotifyOutOfBandNV(VkQueue queue, const VkOutOfBandQueueTypeInfoNV*
    pQueueTypeInfo)
{
	DEVICE(queue)->QueueNotifyOutOfBandNV(queue, pQueueTypeInfo);
}

SHOWN VkResult VKAPI_CALL
vkQueuePresentKHR(VkQueue queue, const VkPresentInfoKHR* pPresentInfo)
{
	return DEVICE(queue)->QueuePresentKHR(queue, pPresentInfo);
}

VkResult VKAPI_CALL
vkQueueSetPerfHintQCOM(VkQueue queue, const VkPerfHintInfoQCOM* pPerfHintInfo)
{
	return DEVICE(queue)->QueueSetPerfHintQCOM(queue, pPerfHintInfo);
}

VkResult VKAPI_CALL
vkQueueSetPerformanceConfigurationINTEL(VkQueue queue,
    VkPerformanceConfigurationINTEL configuration)
{
	return DEVICE(queue)->QueueSetPerformanceConfigurationINTEL(queue,
	    configuration);
}

SHOWN VkResult VKAPI_CALL
vkQueueSubmit(VkQueue queue, uint32_t submitCount, const VkSubmitInfo*
    pSubmits, VkFence fence)
{
	return DEVICE(queue)->QueueSubmit(queue, submitCount, pSubmits, fence);
}

SHOWN VkResult VKAPI_CALL
vkQueueSubmit2(VkQueue queue, uint32_t submitCount, const VkSubmitInfo2*
    pSubmits, VkFence fence)
{
	return DEVICE(queue)->QueueSubmit2(queue, submitCount, pSubmits, fence);
}

VkResult VKAPI_CALL
vkQueueSubmit2KHR(VkQueue queue, uint32_t submitCount, const VkSubmitInfo2*
    pSubmits, VkFence fence)
{
	return DEVICE(queue)->QueueSubmit2KHR(queue, submitCount, pSubmits,
	    fence);
}

SHOWN VkResult VKAPI_CALL
vkQueueWaitIdle(VkQueue queue)
{
	return DEVICE(queue)->QueueWaitIdle(queue);
}

VkResult VKAPI_CALL
vkRegisterCustomBorderColorEXT(VkDevice device, const
    VkSamplerCustomBorderColorCreateInfoEXT* pBorderColor, VkBool32
    requestIndex, uint32_t* pIndex)
{
	return DEVICE(device)->RegisterCustomBorderColorEXT(device, pBorderColor,
	    requestIndex, pIndex);
}

VkResult VKAPI_CALL
vkRegisterDeviceEventEXT(VkDevice device, const VkDeviceEventInfoEXT*
    pDeviceEventInfo, const VkAllocationCallbacks* pAllocator, VkFence* pFence)
{
	return DEVICE(device)->RegisterDeviceEventEXT(device, pDeviceEventInfo,
	    pAllocator, pFence);
}

VkResult VKAPI_CALL
vkRegisterDisplayEventEXT(VkDevice device, VkDisplayKHR display, const
    VkDisplayEventInfoEXT* pDisplayEventInfo, const VkAllocationCallbacks*
    pAllocator, VkFence* pFence)
{
	return DEVICE(device)->RegisterDisplayEventEXT(device, display,
	    pDisplayEventInfo, pAllocator, pFence);
}

VkResult VKAPI_CALL
vkReleaseCapturedPipelineDataKHR(VkDevice device, const
    VkReleaseCapturedPipelineDataInfoKHR* pInfo, const VkAllocationCallbacks*
    pAllocator)
{
	return DEVICE(device)->ReleaseCapturedPipelineDataKHR(device, pInfo,
	    pAllocator);
}

VkResult VKAPI_CALL
vkReleaseDisplayEXT(VkPhysicalDevice physicalDevice, VkDisplayKHR display)
{
	return PHYSICAL(physicalDevice)->calls->ReleaseDisplayEXT(PHYSICAL(physicalDevice)->real, display);
}

VkResult VKAPI_CALL
vkReleasePerformanceConfigurationINTEL(VkDevice device,
    VkPerformanceConfigurationINTEL configuration)
{
	return DEVICE(device)->ReleasePerformanceConfigurationINTEL(device,
	    configuration);
}

void VKAPI_CALL
vkReleaseProfilingLockKHR(VkDevice device)
{
	DEVICE(device)->ReleaseProfilingLockKHR(device);
}

VkResult VKAPI_CALL
vkReleaseSwapchainImagesEXT(VkDevice device, const
    VkReleaseSwapchainImagesInfoKHR* pReleaseInfo)
{
	return DEVICE(device)->ReleaseSwapchainImagesEXT(device, pReleaseInfo);
}

VkResult VKAPI_CALL
vkReleaseSwapchainImagesKHR(VkDevice device, const
    VkReleaseSwapchainImagesInfoKHR* pReleaseInfo)
{
	return DEVICE(device)->ReleaseSwapchainImagesKHR(device, pReleaseInfo);
}

SHOWN VkResult VKAPI_CALL
vkResetCommandBuffer(VkCommandBuffer commandBuffer, VkCommandBufferResetFlags
    flags)
{
	return DEVICE(commandBuffer)->ResetCommandBuffer(commandBuffer, flags);
}

SHOWN VkResult VKAPI_CALL
vkResetCommandPool(VkDevice device, VkCommandPool commandPool,
    VkCommandPoolResetFlags flags)
{
	return DEVICE(device)->ResetCommandPool(device, commandPool, flags);
}

SHOWN VkResult VKAPI_CALL
vkResetDescriptorPool(VkDevice device, VkDescriptorPool descriptorPool,
    VkDescriptorPoolResetFlags flags)
{
	return DEVICE(device)->ResetDescriptorPool(device, descriptorPool,
	    flags);
}

SHOWN VkResult VKAPI_CALL
vkResetEvent(VkDevice device, VkEvent event)
{
	return DEVICE(device)->ResetEvent(device, event);
}

SHOWN VkResult VKAPI_CALL
vkResetFences(VkDevice device, uint32_t fenceCount, const VkFence* pFences)
{
	return DEVICE(device)->ResetFences(device, fenceCount, pFences);
}

VkResult VKAPI_CALL
vkResetGpaSessionAMD(VkDevice device, VkGpaSessionAMD gpaSession)
{
	return DEVICE(device)->ResetGpaSessionAMD(device, gpaSession);
}

SHOWN void VKAPI_CALL
vkResetQueryPool(VkDevice device, VkQueryPool queryPool, uint32_t firstQuery,
    uint32_t queryCount)
{
	DEVICE(device)->ResetQueryPool(device, queryPool, firstQuery,
	    queryCount);
}

void VKAPI_CALL
vkResetQueryPoolEXT(VkDevice device, VkQueryPool queryPool, uint32_t
    firstQuery, uint32_t queryCount)
{
	DEVICE(device)->ResetQueryPoolEXT(device, queryPool, firstQuery,
	    queryCount);
}

VkResult VKAPI_CALL
vkRestoreApplicationDriverStateNV(VkPhysicalDevice physicalDevice, const
    VkApplicationDriverStateRestoreInfoNV* pRestoreInfo)
{
	return PHYSICAL(physicalDevice)->calls->RestoreApplicationDriverStateNV(PHYSICAL(physicalDevice)->real, pRestoreInfo);
}

void VKAPI_CALL
vkSetDeviceMemoryPriorityEXT(VkDevice device, VkDeviceMemory memory, float
    priority)
{
	DEVICE(device)->SetDeviceMemoryPriorityEXT(device, memory, priority);
}

SHOWN VkResult VKAPI_CALL
vkSetEvent(VkDevice device, VkEvent event)
{
	return DEVICE(device)->SetEvent(device, event);
}

VkResult VKAPI_CALL
vkSetGpaDeviceClockModeAMD(VkDevice device, VkGpaDeviceClockModeInfoAMD* pInfo)
{
	return DEVICE(device)->SetGpaDeviceClockModeAMD(device, pInfo);
}

void VKAPI_CALL
vkSetHdrMetadataEXT(VkDevice device, uint32_t swapchainCount, const
    VkSwapchainKHR* pSwapchains, const VkHdrMetadataEXT* pMetadata)
{
	DEVICE(device)->SetHdrMetadataEXT(device, swapchainCount, pSwapchains,
	    pMetadata);
}

void VKAPI_CALL
vkSetLatencyMarkerLegacyNV(VkDevice device, uint64_t frameID, uint32_t marker)
{
	DEVICE(device)->SetLatencyMarkerLegacyNV(device, frameID, marker);
}

void VKAPI_CALL
vkSetLatencyMarkerNV(VkDevice device, VkSwapchainKHR swapchain, const
    VkSetLatencyMarkerInfoNV* pLatencyMarkerInfo)
{
	DEVICE(device)->SetLatencyMarkerNV(device, swapchain,
	    pLatencyMarkerInfo);
}

void VKAPI_CALL
vkSetLatencySleepModeLegacyNV(VkDevice device, VkBool32 lowLatencyMode,
    VkBool32 lowLatencyBoost, uint32_t minimumIntervalUs)
{
	DEVICE(device)->SetLatencySleepModeLegacyNV(device, lowLatencyMode,
	    lowLatencyBoost, minimumIntervalUs);
}

VkResult VKAPI_CALL
vkSetLatencySleepModeNV(VkDevice device, VkSwapchainKHR swapchain, const
    VkLatencySleepModeInfoNV* pSleepModeInfo)
{
	return DEVICE(device)->SetLatencySleepModeNV(device, swapchain,
	    pSleepModeInfo);
}

void VKAPI_CALL
vkSetLocalDimmingAMD(VkDevice device, VkSwapchainKHR swapChain, VkBool32
    localDimmingEnable)
{
	DEVICE(device)->SetLocalDimmingAMD(device, swapChain,
	    localDimmingEnable);
}

SHOWN VkResult VKAPI_CALL
vkSetPrivateData(VkDevice device, VkObjectType objectType, uint64_t
    objectHandle, VkPrivateDataSlot privateDataSlot, uint64_t data)
{
	return DEVICE(device)->SetPrivateData(device, objectType, objectHandle,
	    privateDataSlot, data);
}

VkResult VKAPI_CALL
vkSetPrivateDataEXT(VkDevice device, VkObjectType objectType, uint64_t
    objectHandle, VkPrivateDataSlot privateDataSlot, uint64_t data)
{
	return DEVICE(device)->SetPrivateDataEXT(device, objectType, objectHandle,
	    privateDataSlot, data);
}

VkResult VKAPI_CALL
vkSetSwapchainPresentTimingQueueSizeEXT(VkDevice device, VkSwapchainKHR
    swapchain, uint32_t size)
{
	return DEVICE(device)->SetSwapchainPresentTimingQueueSizeEXT(device,
	    swapchain, size);
}

void VKAPI_CALL
vkShutdownLatencyDeviceLegacyNV(VkDevice device)
{
	DEVICE(device)->ShutdownLatencyDeviceLegacyNV(device);
}

SHOWN VkResult VKAPI_CALL
vkSignalSemaphore(VkDevice device, const VkSemaphoreSignalInfo* pSignalInfo)
{
	return DEVICE(device)->SignalSemaphore(device, pSignalInfo);
}

VkResult VKAPI_CALL
vkSignalSemaphoreKHR(VkDevice device, const VkSemaphoreSignalInfo* pSignalInfo)
{
	return DEVICE(device)->SignalSemaphoreKHR(device, pSignalInfo);
}

SHOWN VkResult VKAPI_CALL
vkTransitionImageLayout(VkDevice device, uint32_t transitionCount, const
    VkHostImageLayoutTransitionInfo* pTransitions)
{
	return DEVICE(device)->TransitionImageLayout(device, transitionCount,
	    pTransitions);
}

VkResult VKAPI_CALL
vkTransitionImageLayoutEXT(VkDevice device, uint32_t transitionCount, const
    VkHostImageLayoutTransitionInfo* pTransitions)
{
	return DEVICE(device)->TransitionImageLayoutEXT(device, transitionCount,
	    pTransitions);
}

SHOWN void VKAPI_CALL
vkTrimCommandPool(VkDevice device, VkCommandPool commandPool,
    VkCommandPoolTrimFlags flags)
{
	DEVICE(device)->TrimCommandPool(device, commandPool, flags);
}

void VKAPI_CALL
vkTrimCommandPoolKHR(VkDevice device, VkCommandPool commandPool,
    VkCommandPoolTrimFlags flags)
{
	DEVICE(device)->TrimCommandPoolKHR(device, commandPool, flags);
}

void VKAPI_CALL
vkUninitializePerformanceApiINTEL(VkDevice device)
{
	DEVICE(device)->UninitializePerformanceApiINTEL(device);
}

SHOWN void VKAPI_CALL
vkUnmapMemory(VkDevice device, VkDeviceMemory memory)
{
	DEVICE(device)->UnmapMemory(device, memory);
}

SHOWN VkResult VKAPI_CALL
vkUnmapMemory2(VkDevice device, const VkMemoryUnmapInfo* pMemoryUnmapInfo)
{
	return DEVICE(device)->UnmapMemory2(device, pMemoryUnmapInfo);
}

VkResult VKAPI_CALL
vkUnmapMemory2KHR(VkDevice device, const VkMemoryUnmapInfo* pMemoryUnmapInfo)
{
	return DEVICE(device)->UnmapMemory2KHR(device, pMemoryUnmapInfo);
}

void VKAPI_CALL
vkUnregisterCustomBorderColorEXT(VkDevice device, uint32_t index)
{
	DEVICE(device)->UnregisterCustomBorderColorEXT(device, index);
}

SHOWN void VKAPI_CALL
vkUpdateDescriptorSetWithTemplate(VkDevice device, VkDescriptorSet
    descriptorSet, VkDescriptorUpdateTemplate descriptorUpdateTemplate, const
    void* pData)
{
	DEVICE(device)->UpdateDescriptorSetWithTemplate(device, descriptorSet,
	    descriptorUpdateTemplate, pData);
}

void VKAPI_CALL
vkUpdateDescriptorSetWithTemplateKHR(VkDevice device, VkDescriptorSet
    descriptorSet, VkDescriptorUpdateTemplate descriptorUpdateTemplate, const
    void* pData)
{
	DEVICE(device)->UpdateDescriptorSetWithTemplateKHR(device, descriptorSet,
	    descriptorUpdateTemplate, pData);
}

SHOWN void VKAPI_CALL
vkUpdateDescriptorSets(VkDevice device, uint32_t descriptorWriteCount, const
    VkWriteDescriptorSet* pDescriptorWrites, uint32_t descriptorCopyCount,
    const VkCopyDescriptorSet* pDescriptorCopies)
{
	DEVICE(device)->UpdateDescriptorSets(device, descriptorWriteCount,
	    pDescriptorWrites, descriptorCopyCount, pDescriptorCopies);
}

void VKAPI_CALL
vkUpdateIndirectExecutionSetPipelineEXT(VkDevice device,
    VkIndirectExecutionSetEXT indirectExecutionSet, uint32_t
    executionSetWriteCount, const VkWriteIndirectExecutionSetPipelineEXT*
    pExecutionSetWrites)
{
	DEVICE(device)->UpdateIndirectExecutionSetPipelineEXT(device,
	    indirectExecutionSet, executionSetWriteCount, pExecutionSetWrites);
}

void VKAPI_CALL
vkUpdateIndirectExecutionSetShaderEXT(VkDevice device,
    VkIndirectExecutionSetEXT indirectExecutionSet, uint32_t
    executionSetWriteCount, const VkWriteIndirectExecutionSetShaderEXT*
    pExecutionSetWrites)
{
	DEVICE(device)->UpdateIndirectExecutionSetShaderEXT(device,
	    indirectExecutionSet, executionSetWriteCount, pExecutionSetWrites);
}

SHOWN VkResult VKAPI_CALL
vkWaitForFences(VkDevice device, uint32_t fenceCount, const VkFence* pFences,
    VkBool32 waitAll, uint64_t timeout)
{
	return DEVICE(device)->WaitForFences(device, fenceCount, pFences, waitAll,
	    timeout);
}

VkResult VKAPI_CALL
vkWaitForPresent2KHR(VkDevice device, VkSwapchainKHR swapchain, const
    VkPresentWait2InfoKHR* pPresentWait2Info)
{
	return DEVICE(device)->WaitForPresent2KHR(device, swapchain,
	    pPresentWait2Info);
}

VkResult VKAPI_CALL
vkWaitForPresentKHR(VkDevice device, VkSwapchainKHR swapchain, uint64_t
    presentId, uint64_t timeout)
{
	return DEVICE(device)->WaitForPresentKHR(device, swapchain, presentId,
	    timeout);
}

SHOWN VkResult VKAPI_CALL
vkWaitSemaphores(VkDevice device, const VkSemaphoreWaitInfo* pWaitInfo,
    uint64_t timeout)
{
	return DEVICE(device)->WaitSemaphores(device, pWaitInfo, timeout);
}

VkResult VKAPI_CALL
vkWaitSemaphoresKHR(VkDevice device, const VkSemaphoreWaitInfo* pWaitInfo,
    uint64_t timeout)
{
	return DEVICE(device)->WaitSemaphoresKHR(device, pWaitInfo, timeout);
}

VkResult VKAPI_CALL
vkWriteAccelerationStructuresPropertiesKHR(VkDevice device, uint32_t
    accelerationStructureCount, const VkAccelerationStructureKHR*
    pAccelerationStructures, VkQueryType queryType, size_t dataSize, void*
    pData, size_t stride)
{
	return DEVICE(device)->WriteAccelerationStructuresPropertiesKHR(device,
	    accelerationStructureCount, pAccelerationStructures, queryType, dataSize,
	    pData, stride);
}

VkResult VKAPI_CALL
vkWriteMicromapsPropertiesEXT(VkDevice device, uint32_t micromapCount, const
    VkMicromapEXT* pMicromaps, VkQueryType queryType, size_t dataSize, void*
    pData, size_t stride)
{
	return DEVICE(device)->WriteMicromapsPropertiesEXT(device, micromapCount,
	    pMicromaps, queryType, dataSize, pData, stride);
}

VkResult VKAPI_CALL
vkWriteResourceDescriptorsEXT(VkDevice device, uint32_t resourceCount, const
    VkResourceDescriptorInfoEXT* pResources, const VkHostAddressRangeEXT*
    pDescriptors)
{
	return DEVICE(device)->WriteResourceDescriptorsEXT(device, resourceCount,
	    pResources, pDescriptors);
}

VkResult VKAPI_CALL
vkWriteSamplerDescriptorsEXT(VkDevice device, uint32_t samplerCount, const
    VkSamplerCreateInfo* pSamplers, const VkHostAddressRangeEXT* pDescriptors)
{
	return DEVICE(device)->WriteSamplerDescriptorsEXT(device, samplerCount,
	    pSamplers, pDescriptors);
}

const struct call calls[] = {
	{ "vkAcquireDrmDisplayEXT", PHYSICAL, offsetof(struct driver_calls,
	    AcquireDrmDisplayEXT), (PFN_vkVoidFunction)vkAcquireDrmDisplayEXT, 0,
	    false },
	{ "vkAcquireNextImage2KHR", DEVICE, offsetof(struct device_calls,
	    AcquireNextImage2KHR), (PFN_vkVoidFunction)vkAcquireNextImage2KHR, 1,
	    false },
	{ "vkAcquireNextImageKHR", DEVICE, offsetof(struct device_calls,
	    AcquireNextImageKHR), (PFN_vkVoidFunction)vkAcquireNextImageKHR, 2, false
	    },
	{ "vkAcquirePerformanceConfigurationINTEL", DEVICE, offsetof(struct
	    device_calls, AcquirePerformanceConfigurationINTEL),
	    (PFN_vkVoidFunction)vkAcquirePerformanceConfigurationINTEL, 3, false
	    },
	{ "vkAcquireProfilingLockKHR", DEVICE, offsetof(struct device_calls,
	    AcquireProfilingLockKHR), (PFN_vkVoidFunction)vkAcquireProfilingLockKHR,
	    4, false },
	{ "vkAcquireXlibDisplayEXT", PHYSICAL, offsetof(struct driver_calls,
	    AcquireXlibDisplayEXT), (PFN_vkVoidFunction)vkAcquireXlibDisplayEXT, 5,
	    false },
	{ "vkAllocateCommandBuffers", DEVICE, offsetof(struct device_calls,
	    AllocateCommandBuffers), (PFN_vkVoidFunction)vkAllocateCommandBuffers, 6,
	    true },
	{ "vkAllocateDescriptorSets", DEVICE, offsetof(struct device_calls,
	    AllocateDescriptorSets), (PFN_vkVoidFunction)vkAllocateDescriptorSets, 7,
	    false },
	{ "vkAllocateMemory", DEVICE, offsetof(struct device_calls, AllocateMemory),
	    (PFN_vkVoidFunction)vkAllocateMemory, 8, false },
	{ "vkAntiLagUpdateAMD", DEVICE, offsetof(struct device_calls,
	    AntiLagUpdateAMD), (PFN_vkVoidFunction)vkAntiLagUpdateAMD, 9, false
	    },
	{ "vkBeginCommandBuffer", DEVICE, offsetof(struct device_calls,
	    BeginCommandBuffer), (PFN_vkVoidFunction)vkBeginCommandBuffer, 10, false
	    },
	{ "vkBindAccelerationStructureMemoryNV", DEVICE, offsetof(struct device_calls,
	    BindAccelerationStructureMemoryNV),
	    (PFN_vkVoidFunction)vkBindAccelerationStructureMemoryNV, 11, false
	    },
	{ "vkBindBufferMemory", DEVICE, offsetof(struct device_calls,
	    BindBufferMemory), (PFN_vkVoidFunction)vkBindBufferMemory, 12, false
	    },
	{ "vkBindBufferMemory2", DEVICE, offsetof(struct device_calls,
	    BindBufferMemory2), (PFN_vkVoidFunction)vkBindBufferMemory2, 14, false
	    },
	{ "vkBindBufferMemory2KHR", DEVICE, offsetof(struct device_calls,
	    BindBufferMemory2KHR), (PFN_vkVoidFunction)vkBindBufferMemory2KHR, 13,
	    false },
	{ "vkBindDataGraphPipelineSessionMemoryARM", DEVICE, offsetof(struct
	    device_calls, BindDataGraphPipelineSessionMemoryARM),
	    (PFN_vkVoidFunction)vkBindDataGraphPipelineSessionMemoryARM, 15, false
	    },
	{ "vkBindImageMemory", DEVICE, offsetof(struct device_calls, BindImageMemory),
	    (PFN_vkVoidFunction)vkBindImageMemory, 16, false },
	{ "vkBindImageMemory2", DEVICE, offsetof(struct device_calls,
	    BindImageMemory2), (PFN_vkVoidFunction)vkBindImageMemory2, 18, false
	    },
	{ "vkBindImageMemory2KHR", DEVICE, offsetof(struct device_calls,
	    BindImageMemory2KHR), (PFN_vkVoidFunction)vkBindImageMemory2KHR, 17, false
	    },
	{ "vkBindOpticalFlowSessionImageNV", DEVICE, offsetof(struct device_calls,
	    BindOpticalFlowSessionImageNV),
	    (PFN_vkVoidFunction)vkBindOpticalFlowSessionImageNV, 19, false },
	{ "vkBindTensorMemoryARM", DEVICE, offsetof(struct device_calls,
	    BindTensorMemoryARM), (PFN_vkVoidFunction)vkBindTensorMemoryARM, 20, false
	    },
	{ "vkBuildAccelerationStructuresKHR", DEVICE, offsetof(struct device_calls,
	    BuildAccelerationStructuresKHR),
	    (PFN_vkVoidFunction)vkBuildAccelerationStructuresKHR, 21, false },
	{ "vkBuildMicromapsEXT", DEVICE, offsetof(struct device_calls,
	    BuildMicromapsEXT), (PFN_vkVoidFunction)vkBuildMicromapsEXT, 22, false
	    },
	{ "vkClearShaderInstrumentationMetricsARM", DEVICE, offsetof(struct
	    device_calls, ClearShaderInstrumentationMetricsARM),
	    (PFN_vkVoidFunction)vkClearShaderInstrumentationMetricsARM, 23, false
	    },
	{ "vkCmdBeginConditionalRendering2EXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginConditionalRendering2EXT),
	    (PFN_vkVoidFunction)vkCmdBeginConditionalRendering2EXT, 24, false },
	{ "vkCmdBeginConditionalRenderingEXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginConditionalRenderingEXT),
	    (PFN_vkVoidFunction)vkCmdBeginConditionalRenderingEXT, 25, false },
	{ "vkCmdBeginCustomResolveEXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginCustomResolveEXT), (PFN_vkVoidFunction)vkCmdBeginCustomResolveEXT,
	    26, false },
	{ "vkCmdBeginDebugUtilsLabelEXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginDebugUtilsLabelEXT),
	    (PFN_vkVoidFunction)vkCmdBeginDebugUtilsLabelEXT, 27, false },
	{ "vkCmdBeginGpaSampleAMD", DEVICE, offsetof(struct device_calls,
	    CmdBeginGpaSampleAMD), (PFN_vkVoidFunction)vkCmdBeginGpaSampleAMD, 28,
	    false },
	{ "vkCmdBeginGpaSessionAMD", DEVICE, offsetof(struct device_calls,
	    CmdBeginGpaSessionAMD), (PFN_vkVoidFunction)vkCmdBeginGpaSessionAMD, 29,
	    false },
	{ "vkCmdBeginPerTileExecutionQCOM", DEVICE, offsetof(struct device_calls,
	    CmdBeginPerTileExecutionQCOM),
	    (PFN_vkVoidFunction)vkCmdBeginPerTileExecutionQCOM, 30, false },
	{ "vkCmdBeginQuery", DEVICE, offsetof(struct device_calls, CmdBeginQuery),
	    (PFN_vkVoidFunction)vkCmdBeginQuery, 31, false },
	{ "vkCmdBeginQueryIndexedEXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginQueryIndexedEXT), (PFN_vkVoidFunction)vkCmdBeginQueryIndexedEXT,
	    32, false },
	{ "vkCmdBeginRenderPass", DEVICE, offsetof(struct device_calls,
	    CmdBeginRenderPass), (PFN_vkVoidFunction)vkCmdBeginRenderPass, 33, false
	    },
	{ "vkCmdBeginRenderPass2", DEVICE, offsetof(struct device_calls,
	    CmdBeginRenderPass2), (PFN_vkVoidFunction)vkCmdBeginRenderPass2, 35, false
	    },
	{ "vkCmdBeginRenderPass2KHR", DEVICE, offsetof(struct device_calls,
	    CmdBeginRenderPass2KHR), (PFN_vkVoidFunction)vkCmdBeginRenderPass2KHR, 34,
	    false },
	{ "vkCmdBeginRendering", DEVICE, offsetof(struct device_calls,
	    CmdBeginRendering), (PFN_vkVoidFunction)vkCmdBeginRendering, 37, false
	    },
	{ "vkCmdBeginRenderingKHR", DEVICE, offsetof(struct device_calls,
	    CmdBeginRenderingKHR), (PFN_vkVoidFunction)vkCmdBeginRenderingKHR, 36,
	    false },
	{ "vkCmdBeginShaderInstrumentationARM", DEVICE, offsetof(struct device_calls,
	    CmdBeginShaderInstrumentationARM),
	    (PFN_vkVoidFunction)vkCmdBeginShaderInstrumentationARM, 38, false },
	{ "vkCmdBeginTransformFeedback2EXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginTransformFeedback2EXT),
	    (PFN_vkVoidFunction)vkCmdBeginTransformFeedback2EXT, 39, false },
	{ "vkCmdBeginTransformFeedbackEXT", DEVICE, offsetof(struct device_calls,
	    CmdBeginTransformFeedbackEXT),
	    (PFN_vkVoidFunction)vkCmdBeginTransformFeedbackEXT, 40, false },
	{ "vkCmdBindDescriptorBufferEmbeddedSamplers2EXT", DEVICE, offsetof(struct
	    device_calls, CmdBindDescriptorBufferEmbeddedSamplers2EXT),
	    (PFN_vkVoidFunction)vkCmdBindDescriptorBufferEmbeddedSamplers2EXT, 41,
	    false },
	{ "vkCmdBindDescriptorBufferEmbeddedSamplersEXT", DEVICE, offsetof(struct
	    device_calls, CmdBindDescriptorBufferEmbeddedSamplersEXT),
	    (PFN_vkVoidFunction)vkCmdBindDescriptorBufferEmbeddedSamplersEXT, 42,
	    false },
	{ "vkCmdBindDescriptorBuffersEXT", DEVICE, offsetof(struct device_calls,
	    CmdBindDescriptorBuffersEXT),
	    (PFN_vkVoidFunction)vkCmdBindDescriptorBuffersEXT, 43, false },
	{ "vkCmdBindDescriptorSets", DEVICE, offsetof(struct device_calls,
	    CmdBindDescriptorSets), (PFN_vkVoidFunction)vkCmdBindDescriptorSets, 44,
	    false },
	{ "vkCmdBindDescriptorSets2", DEVICE, offsetof(struct device_calls,
	    CmdBindDescriptorSets2), (PFN_vkVoidFunction)vkCmdBindDescriptorSets2, 46,
	    false },
	{ "vkCmdBindDescriptorSets2KHR", DEVICE, offsetof(struct device_calls,
	    CmdBindDescriptorSets2KHR),
	    (PFN_vkVoidFunction)vkCmdBindDescriptorSets2KHR, 45, false },
	{ "vkCmdBindIndexBuffer", DEVICE, offsetof(struct device_calls,
	    CmdBindIndexBuffer), (PFN_vkVoidFunction)vkCmdBindIndexBuffer, 47, false
	    },
	{ "vkCmdBindIndexBuffer2", DEVICE, offsetof(struct device_calls,
	    CmdBindIndexBuffer2), (PFN_vkVoidFunction)vkCmdBindIndexBuffer2, 49, false
	    },
	{ "vkCmdBindIndexBuffer2KHR", DEVICE, offsetof(struct device_calls,
	    CmdBindIndexBuffer2KHR), (PFN_vkVoidFunction)vkCmdBindIndexBuffer2KHR, 48,
	    false },
	{ "vkCmdBindIndexBuffer3KHR", DEVICE, offsetof(struct device_calls,
	    CmdBindIndexBuffer3KHR), (PFN_vkVoidFunction)vkCmdBindIndexBuffer3KHR, 50,
	    false },
	{ "vkCmdBindInvocationMaskHUAWEI", DEVICE, offsetof(struct device_calls,
	    CmdBindInvocationMaskHUAWEI),
	    (PFN_vkVoidFunction)vkCmdBindInvocationMaskHUAWEI, 51, false },
	{ "vkCmdBindPipeline", DEVICE, offsetof(struct device_calls, CmdBindPipeline),
	    (PFN_vkVoidFunction)vkCmdBindPipeline, 52, false },
	{ "vkCmdBindPipelineShaderGroupNV", DEVICE, offsetof(struct device_calls,
	    CmdBindPipelineShaderGroupNV),
	    (PFN_vkVoidFunction)vkCmdBindPipelineShaderGroupNV, 53, false },
	{ "vkCmdBindResourceHeapEXT", DEVICE, offsetof(struct device_calls,
	    CmdBindResourceHeapEXT), (PFN_vkVoidFunction)vkCmdBindResourceHeapEXT, 54,
	    false },
	{ "vkCmdBindSamplerHeapEXT", DEVICE, offsetof(struct device_calls,
	    CmdBindSamplerHeapEXT), (PFN_vkVoidFunction)vkCmdBindSamplerHeapEXT, 55,
	    false },
	{ "vkCmdBindShadersEXT", DEVICE, offsetof(struct device_calls,
	    CmdBindShadersEXT), (PFN_vkVoidFunction)vkCmdBindShadersEXT, 56, false
	    },
	{ "vkCmdBindShadingRateImageNV", DEVICE, offsetof(struct device_calls,
	    CmdBindShadingRateImageNV),
	    (PFN_vkVoidFunction)vkCmdBindShadingRateImageNV, 57, false },
	{ "vkCmdBindTileMemoryQCOM", DEVICE, offsetof(struct device_calls,
	    CmdBindTileMemoryQCOM), (PFN_vkVoidFunction)vkCmdBindTileMemoryQCOM, 58,
	    false },
	{ "vkCmdBindTransformFeedbackBuffers2EXT", DEVICE, offsetof(struct
	    device_calls, CmdBindTransformFeedbackBuffers2EXT),
	    (PFN_vkVoidFunction)vkCmdBindTransformFeedbackBuffers2EXT, 59, false
	    },
	{ "vkCmdBindTransformFeedbackBuffersEXT", DEVICE, offsetof(struct
	    device_calls, CmdBindTransformFeedbackBuffersEXT),
	    (PFN_vkVoidFunction)vkCmdBindTransformFeedbackBuffersEXT, 60, false
	    },
	{ "vkCmdBindVertexBuffers", DEVICE, offsetof(struct device_calls,
	    CmdBindVertexBuffers), (PFN_vkVoidFunction)vkCmdBindVertexBuffers, 61,
	    false },
	{ "vkCmdBindVertexBuffers2", DEVICE, offsetof(struct device_calls,
	    CmdBindVertexBuffers2), (PFN_vkVoidFunction)vkCmdBindVertexBuffers2, 63,
	    false },
	{ "vkCmdBindVertexBuffers2EXT", DEVICE, offsetof(struct device_calls,
	    CmdBindVertexBuffers2EXT), (PFN_vkVoidFunction)vkCmdBindVertexBuffers2EXT,
	    62, false },
	{ "vkCmdBindVertexBuffers3KHR", DEVICE, offsetof(struct device_calls,
	    CmdBindVertexBuffers3KHR), (PFN_vkVoidFunction)vkCmdBindVertexBuffers3KHR,
	    64, false },
	{ "vkCmdBlitImage", DEVICE, offsetof(struct device_calls, CmdBlitImage),
	    (PFN_vkVoidFunction)vkCmdBlitImage, 65, false },
	{ "vkCmdBlitImage2", DEVICE, offsetof(struct device_calls, CmdBlitImage2),
	    (PFN_vkVoidFunction)vkCmdBlitImage2, 67, false },
	{ "vkCmdBlitImage2KHR", DEVICE, offsetof(struct device_calls,
	    CmdBlitImage2KHR), (PFN_vkVoidFunction)vkCmdBlitImage2KHR, 66, false
	    },
	{ "vkCmdBuildAccelerationStructureNV", DEVICE, offsetof(struct device_calls,
	    CmdBuildAccelerationStructureNV),
	    (PFN_vkVoidFunction)vkCmdBuildAccelerationStructureNV, 68, false },
	{ "vkCmdBuildAccelerationStructuresIndirectKHR", DEVICE, offsetof(struct
	    device_calls, CmdBuildAccelerationStructuresIndirectKHR),
	    (PFN_vkVoidFunction)vkCmdBuildAccelerationStructuresIndirectKHR, 69, false
	    },
	{ "vkCmdBuildAccelerationStructuresKHR", DEVICE, offsetof(struct device_calls,
	    CmdBuildAccelerationStructuresKHR),
	    (PFN_vkVoidFunction)vkCmdBuildAccelerationStructuresKHR, 70, false
	    },
	{ "vkCmdBuildClusterAccelerationStructureIndirectNV", DEVICE, offsetof(struct
	    device_calls, CmdBuildClusterAccelerationStructureIndirectNV),
	    (PFN_vkVoidFunction)vkCmdBuildClusterAccelerationStructureIndirectNV, 71,
	    false },
	{ "vkCmdBuildMicromapsEXT", DEVICE, offsetof(struct device_calls,
	    CmdBuildMicromapsEXT), (PFN_vkVoidFunction)vkCmdBuildMicromapsEXT, 72,
	    false },
	{ "vkCmdBuildPartitionedAccelerationStructuresNV", DEVICE, offsetof(struct
	    device_calls, CmdBuildPartitionedAccelerationStructuresNV),
	    (PFN_vkVoidFunction)vkCmdBuildPartitionedAccelerationStructuresNV, 73,
	    false },
	{ "vkCmdClearAttachments", DEVICE, offsetof(struct device_calls,
	    CmdClearAttachments), (PFN_vkVoidFunction)vkCmdClearAttachments, 74, false
	    },
	{ "vkCmdClearColorImage", DEVICE, offsetof(struct device_calls,
	    CmdClearColorImage), (PFN_vkVoidFunction)vkCmdClearColorImage, 75, false
	    },
	{ "vkCmdClearDepthStencilImage", DEVICE, offsetof(struct device_calls,
	    CmdClearDepthStencilImage),
	    (PFN_vkVoidFunction)vkCmdClearDepthStencilImage, 76, false },
	{ "vkCmdConvertCooperativeVectorMatrixEXT", DEVICE, offsetof(struct
	    device_calls, CmdConvertCooperativeVectorMatrixEXT),
	    (PFN_vkVoidFunction)vkCmdConvertCooperativeVectorMatrixEXT, 78, false
	    },
	{ "vkCmdConvertCooperativeVectorMatrixNV", DEVICE, offsetof(struct
	    device_calls, CmdConvertCooperativeVectorMatrixNV),
	    (PFN_vkVoidFunction)vkCmdConvertCooperativeVectorMatrixNV, 77, false
	    },
	{ "vkCmdCopyAccelerationStructureKHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyAccelerationStructureKHR),
	    (PFN_vkVoidFunction)vkCmdCopyAccelerationStructureKHR, 79, false },
	{ "vkCmdCopyAccelerationStructureNV", DEVICE, offsetof(struct device_calls,
	    CmdCopyAccelerationStructureNV),
	    (PFN_vkVoidFunction)vkCmdCopyAccelerationStructureNV, 80, false },
	{ "vkCmdCopyAccelerationStructureToMemoryKHR", DEVICE, offsetof(struct
	    device_calls, CmdCopyAccelerationStructureToMemoryKHR),
	    (PFN_vkVoidFunction)vkCmdCopyAccelerationStructureToMemoryKHR, 81, false
	    },
	{ "vkCmdCopyBuffer", DEVICE, offsetof(struct device_calls, CmdCopyBuffer),
	    (PFN_vkVoidFunction)vkCmdCopyBuffer, 82, false },
	{ "vkCmdCopyBuffer2", DEVICE, offsetof(struct device_calls, CmdCopyBuffer2),
	    (PFN_vkVoidFunction)vkCmdCopyBuffer2, 84, false },
	{ "vkCmdCopyBuffer2KHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyBuffer2KHR), (PFN_vkVoidFunction)vkCmdCopyBuffer2KHR, 83, false
	    },
	{ "vkCmdCopyBufferToImage", DEVICE, offsetof(struct device_calls,
	    CmdCopyBufferToImage), (PFN_vkVoidFunction)vkCmdCopyBufferToImage, 85,
	    false },
	{ "vkCmdCopyBufferToImage2", DEVICE, offsetof(struct device_calls,
	    CmdCopyBufferToImage2), (PFN_vkVoidFunction)vkCmdCopyBufferToImage2, 87,
	    false },
	{ "vkCmdCopyBufferToImage2KHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyBufferToImage2KHR), (PFN_vkVoidFunction)vkCmdCopyBufferToImage2KHR,
	    86, false },
	{ "vkCmdCopyGpaSessionResultsAMD", DEVICE, offsetof(struct device_calls,
	    CmdCopyGpaSessionResultsAMD),
	    (PFN_vkVoidFunction)vkCmdCopyGpaSessionResultsAMD, 88, false },
	{ "vkCmdCopyImage", DEVICE, offsetof(struct device_calls, CmdCopyImage),
	    (PFN_vkVoidFunction)vkCmdCopyImage, 89, false },
	{ "vkCmdCopyImage2", DEVICE, offsetof(struct device_calls, CmdCopyImage2),
	    (PFN_vkVoidFunction)vkCmdCopyImage2, 91, false },
	{ "vkCmdCopyImage2KHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyImage2KHR), (PFN_vkVoidFunction)vkCmdCopyImage2KHR, 90, false
	    },
	{ "vkCmdCopyImageToBuffer", DEVICE, offsetof(struct device_calls,
	    CmdCopyImageToBuffer), (PFN_vkVoidFunction)vkCmdCopyImageToBuffer, 92,
	    false },
	{ "vkCmdCopyImageToBuffer2", DEVICE, offsetof(struct device_calls,
	    CmdCopyImageToBuffer2), (PFN_vkVoidFunction)vkCmdCopyImageToBuffer2, 94,
	    false },
	{ "vkCmdCopyImageToBuffer2KHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyImageToBuffer2KHR), (PFN_vkVoidFunction)vkCmdCopyImageToBuffer2KHR,
	    93, false },
	{ "vkCmdCopyImageToMemoryKHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyImageToMemoryKHR), (PFN_vkVoidFunction)vkCmdCopyImageToMemoryKHR,
	    95, false },
	{ "vkCmdCopyMemoryIndirectKHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryIndirectKHR), (PFN_vkVoidFunction)vkCmdCopyMemoryIndirectKHR,
	    96, false },
	{ "vkCmdCopyMemoryIndirectNV", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryIndirectNV), (PFN_vkVoidFunction)vkCmdCopyMemoryIndirectNV,
	    97, false },
	{ "vkCmdCopyMemoryKHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryKHR), (PFN_vkVoidFunction)vkCmdCopyMemoryKHR, 98, false
	    },
	{ "vkCmdCopyMemoryToAccelerationStructureKHR", DEVICE, offsetof(struct
	    device_calls, CmdCopyMemoryToAccelerationStructureKHR),
	    (PFN_vkVoidFunction)vkCmdCopyMemoryToAccelerationStructureKHR, 99, false
	    },
	{ "vkCmdCopyMemoryToImageIndirectKHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryToImageIndirectKHR),
	    (PFN_vkVoidFunction)vkCmdCopyMemoryToImageIndirectKHR, 100, false },
	{ "vkCmdCopyMemoryToImageIndirectNV", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryToImageIndirectNV),
	    (PFN_vkVoidFunction)vkCmdCopyMemoryToImageIndirectNV, 101, false },
	{ "vkCmdCopyMemoryToImageKHR", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryToImageKHR), (PFN_vkVoidFunction)vkCmdCopyMemoryToImageKHR,
	    102, false },
	{ "vkCmdCopyMemoryToMicromapEXT", DEVICE, offsetof(struct device_calls,
	    CmdCopyMemoryToMicromapEXT),
	    (PFN_vkVoidFunction)vkCmdCopyMemoryToMicromapEXT, 103, false },
	{ "vkCmdCopyMicromapEXT", DEVICE, offsetof(struct device_calls,
	    CmdCopyMicromapEXT), (PFN_vkVoidFunction)vkCmdCopyMicromapEXT, 104, false
	    },
	{ "vkCmdCopyMicromapToMemoryEXT", DEVICE, offsetof(struct device_calls,
	    CmdCopyMicromapToMemoryEXT),
	    (PFN_vkVoidFunction)vkCmdCopyMicromapToMemoryEXT, 105, false },
	{ "vkCmdCopyQueryPoolResults", DEVICE, offsetof(struct device_calls,
	    CmdCopyQueryPoolResults), (PFN_vkVoidFunction)vkCmdCopyQueryPoolResults,
	    106, false },
	{ "vkCmdCopyQueryPoolResultsToMemoryKHR", DEVICE, offsetof(struct
	    device_calls, CmdCopyQueryPoolResultsToMemoryKHR),
	    (PFN_vkVoidFunction)vkCmdCopyQueryPoolResultsToMemoryKHR, 107, false
	    },
	{ "vkCmdCopyTensorARM", DEVICE, offsetof(struct device_calls,
	    CmdCopyTensorARM), (PFN_vkVoidFunction)vkCmdCopyTensorARM, 108, false
	    },
	{ "vkCmdCuLaunchKernelNVX", DEVICE, offsetof(struct device_calls,
	    CmdCuLaunchKernelNVX), (PFN_vkVoidFunction)vkCmdCuLaunchKernelNVX, 109,
	    false },
	{ "vkCmdDebugMarkerBeginEXT", DEVICE, offsetof(struct device_calls,
	    CmdDebugMarkerBeginEXT), (PFN_vkVoidFunction)vkCmdDebugMarkerBeginEXT,
	    110, false },
	{ "vkCmdDebugMarkerEndEXT", DEVICE, offsetof(struct device_calls,
	    CmdDebugMarkerEndEXT), (PFN_vkVoidFunction)vkCmdDebugMarkerEndEXT, 111,
	    false },
	{ "vkCmdDebugMarkerInsertEXT", DEVICE, offsetof(struct device_calls,
	    CmdDebugMarkerInsertEXT), (PFN_vkVoidFunction)vkCmdDebugMarkerInsertEXT,
	    112, false },
	{ "vkCmdDecompressMemoryEXT", DEVICE, offsetof(struct device_calls,
	    CmdDecompressMemoryEXT), (PFN_vkVoidFunction)vkCmdDecompressMemoryEXT,
	    113, false },
	{ "vkCmdDecompressMemoryIndirectCountEXT", DEVICE, offsetof(struct
	    device_calls, CmdDecompressMemoryIndirectCountEXT),
	    (PFN_vkVoidFunction)vkCmdDecompressMemoryIndirectCountEXT, 114, false
	    },
	{ "vkCmdDecompressMemoryIndirectCountNV", DEVICE, offsetof(struct
	    device_calls, CmdDecompressMemoryIndirectCountNV),
	    (PFN_vkVoidFunction)vkCmdDecompressMemoryIndirectCountNV, 115, false
	    },
	{ "vkCmdDecompressMemoryNV", DEVICE, offsetof(struct device_calls,
	    CmdDecompressMemoryNV), (PFN_vkVoidFunction)vkCmdDecompressMemoryNV, 116,
	    false },
	{ "vkCmdDispatch", DEVICE, offsetof(struct device_calls, CmdDispatch),
	    (PFN_vkVoidFunction)vkCmdDispatch, 117, false },
	{ "vkCmdDispatchBase", DEVICE, offsetof(struct device_calls, CmdDispatchBase),
	    (PFN_vkVoidFunction)vkCmdDispatchBase, 119, false },
	{ "vkCmdDispatchBaseKHR", DEVICE, offsetof(struct device_calls,
	    CmdDispatchBaseKHR), (PFN_vkVoidFunction)vkCmdDispatchBaseKHR, 118, false
	    },
	{ "vkCmdDispatchDataGraphARM", DEVICE, offsetof(struct device_calls,
	    CmdDispatchDataGraphARM), (PFN_vkVoidFunction)vkCmdDispatchDataGraphARM,
	    120, false },
	{ "vkCmdDispatchIndirect", DEVICE, offsetof(struct device_calls,
	    CmdDispatchIndirect), (PFN_vkVoidFunction)vkCmdDispatchIndirect, 121,
	    false },
	{ "vkCmdDispatchIndirect2KHR", DEVICE, offsetof(struct device_calls,
	    CmdDispatchIndirect2KHR), (PFN_vkVoidFunction)vkCmdDispatchIndirect2KHR,
	    122, false },
	{ "vkCmdDispatchTileQCOM", DEVICE, offsetof(struct device_calls,
	    CmdDispatchTileQCOM), (PFN_vkVoidFunction)vkCmdDispatchTileQCOM, 123,
	    false },
	{ "vkCmdDraw", DEVICE, offsetof(struct device_calls, CmdDraw),
	    (PFN_vkVoidFunction)vkCmdDraw, 124, false },
	{ "vkCmdDrawClusterHUAWEI", DEVICE, offsetof(struct device_calls,
	    CmdDrawClusterHUAWEI), (PFN_vkVoidFunction)vkCmdDrawClusterHUAWEI, 125,
	    false },
	{ "vkCmdDrawClusterIndirectHUAWEI", DEVICE, offsetof(struct device_calls,
	    CmdDrawClusterIndirectHUAWEI),
	    (PFN_vkVoidFunction)vkCmdDrawClusterIndirectHUAWEI, 126, false },
	{ "vkCmdDrawIndexed", DEVICE, offsetof(struct device_calls, CmdDrawIndexed),
	    (PFN_vkVoidFunction)vkCmdDrawIndexed, 127, false },
	{ "vkCmdDrawIndexedIndirect", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndexedIndirect), (PFN_vkVoidFunction)vkCmdDrawIndexedIndirect,
	    128, false },
	{ "vkCmdDrawIndexedIndirect2KHR", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndexedIndirect2KHR),
	    (PFN_vkVoidFunction)vkCmdDrawIndexedIndirect2KHR, 129, false },
	{ "vkCmdDrawIndexedIndirectCount", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndexedIndirectCount),
	    (PFN_vkVoidFunction)vkCmdDrawIndexedIndirectCount, 132, false },
	{ "vkCmdDrawIndexedIndirectCount2KHR", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndexedIndirectCount2KHR),
	    (PFN_vkVoidFunction)vkCmdDrawIndexedIndirectCount2KHR, 131, false },
	{ "vkCmdDrawIndexedIndirectCountAMD", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndexedIndirectCountAMD),
	    (PFN_vkVoidFunction)vkCmdDrawIndexedIndirectCountAMD, 133, false },
	{ "vkCmdDrawIndexedIndirectCountKHR", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndexedIndirectCountKHR),
	    (PFN_vkVoidFunction)vkCmdDrawIndexedIndirectCountKHR, 130, false },
	{ "vkCmdDrawIndirect", DEVICE, offsetof(struct device_calls, CmdDrawIndirect),
	    (PFN_vkVoidFunction)vkCmdDrawIndirect, 134, false },
	{ "vkCmdDrawIndirect2KHR", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirect2KHR), (PFN_vkVoidFunction)vkCmdDrawIndirect2KHR, 135,
	    false },
	{ "vkCmdDrawIndirectByteCount2EXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirectByteCount2EXT),
	    (PFN_vkVoidFunction)vkCmdDrawIndirectByteCount2EXT, 136, false },
	{ "vkCmdDrawIndirectByteCountEXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirectByteCountEXT),
	    (PFN_vkVoidFunction)vkCmdDrawIndirectByteCountEXT, 137, false },
	{ "vkCmdDrawIndirectCount", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirectCount), (PFN_vkVoidFunction)vkCmdDrawIndirectCount, 140,
	    false },
	{ "vkCmdDrawIndirectCount2KHR", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirectCount2KHR), (PFN_vkVoidFunction)vkCmdDrawIndirectCount2KHR,
	    139, false },
	{ "vkCmdDrawIndirectCountAMD", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirectCountAMD), (PFN_vkVoidFunction)vkCmdDrawIndirectCountAMD,
	    141, false },
	{ "vkCmdDrawIndirectCountKHR", DEVICE, offsetof(struct device_calls,
	    CmdDrawIndirectCountKHR), (PFN_vkVoidFunction)vkCmdDrawIndirectCountKHR,
	    138, false },
	{ "vkCmdDrawMeshTasksEXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksEXT), (PFN_vkVoidFunction)vkCmdDrawMeshTasksEXT, 142,
	    false },
	{ "vkCmdDrawMeshTasksIndirect2EXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksIndirect2EXT),
	    (PFN_vkVoidFunction)vkCmdDrawMeshTasksIndirect2EXT, 143, false },
	{ "vkCmdDrawMeshTasksIndirectCount2EXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksIndirectCount2EXT),
	    (PFN_vkVoidFunction)vkCmdDrawMeshTasksIndirectCount2EXT, 144, false
	    },
	{ "vkCmdDrawMeshTasksIndirectCountEXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksIndirectCountEXT),
	    (PFN_vkVoidFunction)vkCmdDrawMeshTasksIndirectCountEXT, 145, false
	    },
	{ "vkCmdDrawMeshTasksIndirectCountNV", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksIndirectCountNV),
	    (PFN_vkVoidFunction)vkCmdDrawMeshTasksIndirectCountNV, 146, false },
	{ "vkCmdDrawMeshTasksIndirectEXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksIndirectEXT),
	    (PFN_vkVoidFunction)vkCmdDrawMeshTasksIndirectEXT, 147, false },
	{ "vkCmdDrawMeshTasksIndirectNV", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksIndirectNV),
	    (PFN_vkVoidFunction)vkCmdDrawMeshTasksIndirectNV, 148, false },
	{ "vkCmdDrawMeshTasksNV", DEVICE, offsetof(struct device_calls,
	    CmdDrawMeshTasksNV), (PFN_vkVoidFunction)vkCmdDrawMeshTasksNV, 149, false
	    },
	{ "vkCmdDrawMultiEXT", DEVICE, offsetof(struct device_calls, CmdDrawMultiEXT),
	    (PFN_vkVoidFunction)vkCmdDrawMultiEXT, 150, false },
	{ "vkCmdDrawMultiIndexedEXT", DEVICE, offsetof(struct device_calls,
	    CmdDrawMultiIndexedEXT), (PFN_vkVoidFunction)vkCmdDrawMultiIndexedEXT,
	    151, false },
	{ "vkCmdEndConditionalRenderingEXT", DEVICE, offsetof(struct device_calls,
	    CmdEndConditionalRenderingEXT),
	    (PFN_vkVoidFunction)vkCmdEndConditionalRenderingEXT, 152, false },
	{ "vkCmdEndDebugUtilsLabelEXT", DEVICE, offsetof(struct device_calls,
	    CmdEndDebugUtilsLabelEXT), (PFN_vkVoidFunction)vkCmdEndDebugUtilsLabelEXT,
	    153, false },
	{ "vkCmdEndGpaSampleAMD", DEVICE, offsetof(struct device_calls,
	    CmdEndGpaSampleAMD), (PFN_vkVoidFunction)vkCmdEndGpaSampleAMD, 154, false
	    },
	{ "vkCmdEndGpaSessionAMD", DEVICE, offsetof(struct device_calls,
	    CmdEndGpaSessionAMD), (PFN_vkVoidFunction)vkCmdEndGpaSessionAMD, 155,
	    false },
	{ "vkCmdEndPerTileExecutionQCOM", DEVICE, offsetof(struct device_calls,
	    CmdEndPerTileExecutionQCOM),
	    (PFN_vkVoidFunction)vkCmdEndPerTileExecutionQCOM, 156, false },
	{ "vkCmdEndQuery", DEVICE, offsetof(struct device_calls, CmdEndQuery),
	    (PFN_vkVoidFunction)vkCmdEndQuery, 157, false },
	{ "vkCmdEndQueryIndexedEXT", DEVICE, offsetof(struct device_calls,
	    CmdEndQueryIndexedEXT), (PFN_vkVoidFunction)vkCmdEndQueryIndexedEXT, 158,
	    false },
	{ "vkCmdEndRenderPass", DEVICE, offsetof(struct device_calls,
	    CmdEndRenderPass), (PFN_vkVoidFunction)vkCmdEndRenderPass, 159, false
	    },
	{ "vkCmdEndRenderPass2", DEVICE, offsetof(struct device_calls,
	    CmdEndRenderPass2), (PFN_vkVoidFunction)vkCmdEndRenderPass2, 161, false
	    },
	{ "vkCmdEndRenderPass2KHR", DEVICE, offsetof(struct device_calls,
	    CmdEndRenderPass2KHR), (PFN_vkVoidFunction)vkCmdEndRenderPass2KHR, 160,
	    false },
	{ "vkCmdEndRendering", DEVICE, offsetof(struct device_calls, CmdEndRendering),
	    (PFN_vkVoidFunction)vkCmdEndRendering, 165, false },
	{ "vkCmdEndRendering2EXT", DEVICE, offsetof(struct device_calls,
	    CmdEndRendering2EXT), (PFN_vkVoidFunction)vkCmdEndRendering2EXT, 164,
	    false },
	{ "vkCmdEndRendering2KHR", DEVICE, offsetof(struct device_calls,
	    CmdEndRendering2KHR), (PFN_vkVoidFunction)vkCmdEndRendering2KHR, 163,
	    false },
	{ "vkCmdEndRenderingKHR", DEVICE, offsetof(struct device_calls,
	    CmdEndRenderingKHR), (PFN_vkVoidFunction)vkCmdEndRenderingKHR, 162, false
	    },
	{ "vkCmdEndShaderInstrumentationARM", DEVICE, offsetof(struct device_calls,
	    CmdEndShaderInstrumentationARM),
	    (PFN_vkVoidFunction)vkCmdEndShaderInstrumentationARM, 166, false },
	{ "vkCmdEndTransformFeedback2EXT", DEVICE, offsetof(struct device_calls,
	    CmdEndTransformFeedback2EXT),
	    (PFN_vkVoidFunction)vkCmdEndTransformFeedback2EXT, 167, false },
	{ "vkCmdEndTransformFeedbackEXT", DEVICE, offsetof(struct device_calls,
	    CmdEndTransformFeedbackEXT),
	    (PFN_vkVoidFunction)vkCmdEndTransformFeedbackEXT, 168, false },
	{ "vkCmdExecuteCommands", DEVICE, offsetof(struct device_calls,
	    CmdExecuteCommands), (PFN_vkVoidFunction)vkCmdExecuteCommands, 169, false
	    },
	{ "vkCmdExecuteGeneratedCommandsEXT", DEVICE, offsetof(struct device_calls,
	    CmdExecuteGeneratedCommandsEXT),
	    (PFN_vkVoidFunction)vkCmdExecuteGeneratedCommandsEXT, 170, false },
	{ "vkCmdExecuteGeneratedCommandsNV", DEVICE, offsetof(struct device_calls,
	    CmdExecuteGeneratedCommandsNV),
	    (PFN_vkVoidFunction)vkCmdExecuteGeneratedCommandsNV, 171, false },
	{ "vkCmdFillBuffer", DEVICE, offsetof(struct device_calls, CmdFillBuffer),
	    (PFN_vkVoidFunction)vkCmdFillBuffer, 172, false },
	{ "vkCmdFillMemoryKHR", DEVICE, offsetof(struct device_calls,
	    CmdFillMemoryKHR), (PFN_vkVoidFunction)vkCmdFillMemoryKHR, 173, false
	    },
	{ "vkCmdInsertDebugUtilsLabelEXT", DEVICE, offsetof(struct device_calls,
	    CmdInsertDebugUtilsLabelEXT),
	    (PFN_vkVoidFunction)vkCmdInsertDebugUtilsLabelEXT, 174, false },
	{ "vkCmdNextSubpass", DEVICE, offsetof(struct device_calls, CmdNextSubpass),
	    (PFN_vkVoidFunction)vkCmdNextSubpass, 175, false },
	{ "vkCmdNextSubpass2", DEVICE, offsetof(struct device_calls, CmdNextSubpass2),
	    (PFN_vkVoidFunction)vkCmdNextSubpass2, 177, false },
	{ "vkCmdNextSubpass2KHR", DEVICE, offsetof(struct device_calls,
	    CmdNextSubpass2KHR), (PFN_vkVoidFunction)vkCmdNextSubpass2KHR, 176, false
	    },
	{ "vkCmdOpticalFlowExecuteNV", DEVICE, offsetof(struct device_calls,
	    CmdOpticalFlowExecuteNV), (PFN_vkVoidFunction)vkCmdOpticalFlowExecuteNV,
	    178, false },
	{ "vkCmdPipelineBarrier", DEVICE, offsetof(struct device_calls,
	    CmdPipelineBarrier), (PFN_vkVoidFunction)vkCmdPipelineBarrier, 179, false
	    },
	{ "vkCmdPipelineBarrier2", DEVICE, offsetof(struct device_calls,
	    CmdPipelineBarrier2), (PFN_vkVoidFunction)vkCmdPipelineBarrier2, 181,
	    false },
	{ "vkCmdPipelineBarrier2KHR", DEVICE, offsetof(struct device_calls,
	    CmdPipelineBarrier2KHR), (PFN_vkVoidFunction)vkCmdPipelineBarrier2KHR,
	    180, false },
	{ "vkCmdPreprocessGeneratedCommandsEXT", DEVICE, offsetof(struct device_calls,
	    CmdPreprocessGeneratedCommandsEXT),
	    (PFN_vkVoidFunction)vkCmdPreprocessGeneratedCommandsEXT, 182, false
	    },
	{ "vkCmdPreprocessGeneratedCommandsNV", DEVICE, offsetof(struct device_calls,
	    CmdPreprocessGeneratedCommandsNV),
	    (PFN_vkVoidFunction)vkCmdPreprocessGeneratedCommandsNV, 183, false
	    },
	{ "vkCmdPushConstants", DEVICE, offsetof(struct device_calls,
	    CmdPushConstants), (PFN_vkVoidFunction)vkCmdPushConstants, 184, false
	    },
	{ "vkCmdPushConstants2", DEVICE, offsetof(struct device_calls,
	    CmdPushConstants2), (PFN_vkVoidFunction)vkCmdPushConstants2, 186, false
	    },
	{ "vkCmdPushConstants2KHR", DEVICE, offsetof(struct device_calls,
	    CmdPushConstants2KHR), (PFN_vkVoidFunction)vkCmdPushConstants2KHR, 185,
	    false },
	{ "vkCmdPushDataEXT", DEVICE, offsetof(struct device_calls, CmdPushDataEXT),
	    (PFN_vkVoidFunction)vkCmdPushDataEXT, 187, false },
	{ "vkCmdPushDescriptorSet", DEVICE, offsetof(struct device_calls,
	    CmdPushDescriptorSet), (PFN_vkVoidFunction)vkCmdPushDescriptorSet, 191,
	    false },
	{ "vkCmdPushDescriptorSet2", DEVICE, offsetof(struct device_calls,
	    CmdPushDescriptorSet2), (PFN_vkVoidFunction)vkCmdPushDescriptorSet2, 190,
	    false },
	{ "vkCmdPushDescriptorSet2KHR", DEVICE, offsetof(struct device_calls,
	    CmdPushDescriptorSet2KHR), (PFN_vkVoidFunction)vkCmdPushDescriptorSet2KHR,
	    189, false },
	{ "vkCmdPushDescriptorSetKHR", DEVICE, offsetof(struct device_calls,
	    CmdPushDescriptorSetKHR), (PFN_vkVoidFunction)vkCmdPushDescriptorSetKHR,
	    188, false },
	{ "vkCmdPushDescriptorSetWithTemplate", DEVICE, offsetof(struct device_calls,
	    CmdPushDescriptorSetWithTemplate),
	    (PFN_vkVoidFunction)vkCmdPushDescriptorSetWithTemplate, 195, false
	    },
	{ "vkCmdPushDescriptorSetWithTemplate2", DEVICE, offsetof(struct device_calls,
	    CmdPushDescriptorSetWithTemplate2),
	    (PFN_vkVoidFunction)vkCmdPushDescriptorSetWithTemplate2, 194, false
	    },
	{ "vkCmdPushDescriptorSetWithTemplate2KHR", DEVICE, offsetof(struct
	    device_calls, CmdPushDescriptorSetWithTemplate2KHR),
	    (PFN_vkVoidFunction)vkCmdPushDescriptorSetWithTemplate2KHR, 193, false
	    },
	{ "vkCmdPushDescriptorSetWithTemplateKHR", DEVICE, offsetof(struct
	    device_calls, CmdPushDescriptorSetWithTemplateKHR),
	    (PFN_vkVoidFunction)vkCmdPushDescriptorSetWithTemplateKHR, 192, false
	    },
	{ "vkCmdResetEvent", DEVICE, offsetof(struct device_calls, CmdResetEvent),
	    (PFN_vkVoidFunction)vkCmdResetEvent, 196, false },
	{ "vkCmdResetEvent2", DEVICE, offsetof(struct device_calls, CmdResetEvent2),
	    (PFN_vkVoidFunction)vkCmdResetEvent2, 198, false },
	{ "vkCmdResetEvent2KHR", DEVICE, offsetof(struct device_calls,
	    CmdResetEvent2KHR), (PFN_vkVoidFunction)vkCmdResetEvent2KHR, 197, false
	    },
	{ "vkCmdResetQueryPool", DEVICE, offsetof(struct device_calls,
	    CmdResetQueryPool), (PFN_vkVoidFunction)vkCmdResetQueryPool, 199, false
	    },
	{ "vkCmdResolveImage", DEVICE, offsetof(struct device_calls, CmdResolveImage),
	    (PFN_vkVoidFunction)vkCmdResolveImage, 200, false },
	{ "vkCmdResolveImage2", DEVICE, offsetof(struct device_calls,
	    CmdResolveImage2), (PFN_vkVoidFunction)vkCmdResolveImage2, 202, false
	    },
	{ "vkCmdResolveImage2KHR", DEVICE, offsetof(struct device_calls,
	    CmdResolveImage2KHR), (PFN_vkVoidFunction)vkCmdResolveImage2KHR, 201,
	    false },
	{ "vkCmdSetAlphaToCoverageEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetAlphaToCoverageEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetAlphaToCoverageEnableEXT, 203, false },
	{ "vkCmdSetAlphaToOneEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetAlphaToOneEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetAlphaToOneEnableEXT, 204, false },
	{ "vkCmdSetAttachmentFeedbackLoopEnableEXT", DEVICE, offsetof(struct
	    device_calls, CmdSetAttachmentFeedbackLoopEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetAttachmentFeedbackLoopEnableEXT, 205, false
	    },
	{ "vkCmdSetBlendConstants", DEVICE, offsetof(struct device_calls,
	    CmdSetBlendConstants), (PFN_vkVoidFunction)vkCmdSetBlendConstants, 206,
	    false },
	{ "vkCmdSetCheckpointNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCheckpointNV), (PFN_vkVoidFunction)vkCmdSetCheckpointNV, 207, false
	    },
	{ "vkCmdSetCoarseSampleOrderNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCoarseSampleOrderNV),
	    (PFN_vkVoidFunction)vkCmdSetCoarseSampleOrderNV, 208, false },
	{ "vkCmdSetColorBlendAdvancedEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetColorBlendAdvancedEXT),
	    (PFN_vkVoidFunction)vkCmdSetColorBlendAdvancedEXT, 209, false },
	{ "vkCmdSetColorBlendEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetColorBlendEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetColorBlendEnableEXT, 210, false },
	{ "vkCmdSetColorBlendEquationEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetColorBlendEquationEXT),
	    (PFN_vkVoidFunction)vkCmdSetColorBlendEquationEXT, 211, false },
	{ "vkCmdSetColorWriteEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetColorWriteEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetColorWriteEnableEXT, 212, false },
	{ "vkCmdSetColorWriteMaskEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetColorWriteMaskEXT), (PFN_vkVoidFunction)vkCmdSetColorWriteMaskEXT,
	    213, false },
	{ "vkCmdSetComputeOccupancyPriorityNV", DEVICE, offsetof(struct device_calls,
	    CmdSetComputeOccupancyPriorityNV),
	    (PFN_vkVoidFunction)vkCmdSetComputeOccupancyPriorityNV, 214, false
	    },
	{ "vkCmdSetConservativeRasterizationModeEXT", DEVICE, offsetof(struct
	    device_calls, CmdSetConservativeRasterizationModeEXT),
	    (PFN_vkVoidFunction)vkCmdSetConservativeRasterizationModeEXT, 215, false
	    },
	{ "vkCmdSetCoverageModulationModeNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCoverageModulationModeNV),
	    (PFN_vkVoidFunction)vkCmdSetCoverageModulationModeNV, 216, false },
	{ "vkCmdSetCoverageModulationTableEnableNV", DEVICE, offsetof(struct
	    device_calls, CmdSetCoverageModulationTableEnableNV),
	    (PFN_vkVoidFunction)vkCmdSetCoverageModulationTableEnableNV, 217, false
	    },
	{ "vkCmdSetCoverageModulationTableNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCoverageModulationTableNV),
	    (PFN_vkVoidFunction)vkCmdSetCoverageModulationTableNV, 218, false },
	{ "vkCmdSetCoverageReductionModeNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCoverageReductionModeNV),
	    (PFN_vkVoidFunction)vkCmdSetCoverageReductionModeNV, 219, false },
	{ "vkCmdSetCoverageToColorEnableNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCoverageToColorEnableNV),
	    (PFN_vkVoidFunction)vkCmdSetCoverageToColorEnableNV, 220, false },
	{ "vkCmdSetCoverageToColorLocationNV", DEVICE, offsetof(struct device_calls,
	    CmdSetCoverageToColorLocationNV),
	    (PFN_vkVoidFunction)vkCmdSetCoverageToColorLocationNV, 221, false },
	{ "vkCmdSetCullMode", DEVICE, offsetof(struct device_calls, CmdSetCullMode),
	    (PFN_vkVoidFunction)vkCmdSetCullMode, 223, false },
	{ "vkCmdSetCullModeEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetCullModeEXT), (PFN_vkVoidFunction)vkCmdSetCullModeEXT, 222, false
	    },
	{ "vkCmdSetDepthBias", DEVICE, offsetof(struct device_calls, CmdSetDepthBias),
	    (PFN_vkVoidFunction)vkCmdSetDepthBias, 224, false },
	{ "vkCmdSetDepthBias2EXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthBias2EXT), (PFN_vkVoidFunction)vkCmdSetDepthBias2EXT, 225,
	    false },
	{ "vkCmdSetDepthBiasEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthBiasEnable), (PFN_vkVoidFunction)vkCmdSetDepthBiasEnable, 227,
	    false },
	{ "vkCmdSetDepthBiasEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthBiasEnableEXT), (PFN_vkVoidFunction)vkCmdSetDepthBiasEnableEXT,
	    226, false },
	{ "vkCmdSetDepthBounds", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthBounds), (PFN_vkVoidFunction)vkCmdSetDepthBounds, 228, false
	    },
	{ "vkCmdSetDepthBoundsTestEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthBoundsTestEnable),
	    (PFN_vkVoidFunction)vkCmdSetDepthBoundsTestEnable, 230, false },
	{ "vkCmdSetDepthBoundsTestEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthBoundsTestEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetDepthBoundsTestEnableEXT, 229, false },
	{ "vkCmdSetDepthClampEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthClampEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetDepthClampEnableEXT, 231, false },
	{ "vkCmdSetDepthClampRangeEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthClampRangeEXT), (PFN_vkVoidFunction)vkCmdSetDepthClampRangeEXT,
	    232, false },
	{ "vkCmdSetDepthClipEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthClipEnableEXT), (PFN_vkVoidFunction)vkCmdSetDepthClipEnableEXT,
	    233, false },
	{ "vkCmdSetDepthClipNegativeOneToOneEXT", DEVICE, offsetof(struct
	    device_calls, CmdSetDepthClipNegativeOneToOneEXT),
	    (PFN_vkVoidFunction)vkCmdSetDepthClipNegativeOneToOneEXT, 234, false
	    },
	{ "vkCmdSetDepthCompareOp", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthCompareOp), (PFN_vkVoidFunction)vkCmdSetDepthCompareOp, 236,
	    false },
	{ "vkCmdSetDepthCompareOpEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthCompareOpEXT), (PFN_vkVoidFunction)vkCmdSetDepthCompareOpEXT,
	    235, false },
	{ "vkCmdSetDepthTestEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthTestEnable), (PFN_vkVoidFunction)vkCmdSetDepthTestEnable, 238,
	    false },
	{ "vkCmdSetDepthTestEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthTestEnableEXT), (PFN_vkVoidFunction)vkCmdSetDepthTestEnableEXT,
	    237, false },
	{ "vkCmdSetDepthWriteEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthWriteEnable), (PFN_vkVoidFunction)vkCmdSetDepthWriteEnable,
	    240, false },
	{ "vkCmdSetDepthWriteEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDepthWriteEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetDepthWriteEnableEXT, 239, false },
	{ "vkCmdSetDescriptorBufferOffsets2EXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDescriptorBufferOffsets2EXT),
	    (PFN_vkVoidFunction)vkCmdSetDescriptorBufferOffsets2EXT, 241, false
	    },
	{ "vkCmdSetDescriptorBufferOffsetsEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDescriptorBufferOffsetsEXT),
	    (PFN_vkVoidFunction)vkCmdSetDescriptorBufferOffsetsEXT, 242, false
	    },
	{ "vkCmdSetDeviceMask", DEVICE, offsetof(struct device_calls,
	    CmdSetDeviceMask), (PFN_vkVoidFunction)vkCmdSetDeviceMask, 244, false
	    },
	{ "vkCmdSetDeviceMaskKHR", DEVICE, offsetof(struct device_calls,
	    CmdSetDeviceMaskKHR), (PFN_vkVoidFunction)vkCmdSetDeviceMaskKHR, 243,
	    false },
	{ "vkCmdSetDiscardRectangleEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDiscardRectangleEXT),
	    (PFN_vkVoidFunction)vkCmdSetDiscardRectangleEXT, 245, false },
	{ "vkCmdSetDiscardRectangleEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDiscardRectangleEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetDiscardRectangleEnableEXT, 246, false },
	{ "vkCmdSetDiscardRectangleModeEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetDiscardRectangleModeEXT),
	    (PFN_vkVoidFunction)vkCmdSetDiscardRectangleModeEXT, 247, false },
	{ "vkCmdSetDispatchParametersARM", DEVICE, offsetof(struct device_calls,
	    CmdSetDispatchParametersARM),
	    (PFN_vkVoidFunction)vkCmdSetDispatchParametersARM, 248, false },
	{ "vkCmdSetEvent", DEVICE, offsetof(struct device_calls, CmdSetEvent),
	    (PFN_vkVoidFunction)vkCmdSetEvent, 249, false },
	{ "vkCmdSetEvent2", DEVICE, offsetof(struct device_calls, CmdSetEvent2),
	    (PFN_vkVoidFunction)vkCmdSetEvent2, 251, false },
	{ "vkCmdSetEvent2KHR", DEVICE, offsetof(struct device_calls, CmdSetEvent2KHR),
	    (PFN_vkVoidFunction)vkCmdSetEvent2KHR, 250, false },
	{ "vkCmdSetExclusiveScissorEnableNV", DEVICE, offsetof(struct device_calls,
	    CmdSetExclusiveScissorEnableNV),
	    (PFN_vkVoidFunction)vkCmdSetExclusiveScissorEnableNV, 252, false },
	{ "vkCmdSetExclusiveScissorNV", DEVICE, offsetof(struct device_calls,
	    CmdSetExclusiveScissorNV), (PFN_vkVoidFunction)vkCmdSetExclusiveScissorNV,
	    253, false },
	{ "vkCmdSetExtraPrimitiveOverestimationSizeEXT", DEVICE, offsetof(struct
	    device_calls, CmdSetExtraPrimitiveOverestimationSizeEXT),
	    (PFN_vkVoidFunction)vkCmdSetExtraPrimitiveOverestimationSizeEXT, 254,
	    false },
	{ "vkCmdSetFragmentShadingRateEnumNV", DEVICE, offsetof(struct device_calls,
	    CmdSetFragmentShadingRateEnumNV),
	    (PFN_vkVoidFunction)vkCmdSetFragmentShadingRateEnumNV, 255, false },
	{ "vkCmdSetFragmentShadingRateKHR", DEVICE, offsetof(struct device_calls,
	    CmdSetFragmentShadingRateKHR),
	    (PFN_vkVoidFunction)vkCmdSetFragmentShadingRateKHR, 256, false },
	{ "vkCmdSetFrontFace", DEVICE, offsetof(struct device_calls, CmdSetFrontFace),
	    (PFN_vkVoidFunction)vkCmdSetFrontFace, 258, false },
	{ "vkCmdSetFrontFaceEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetFrontFaceEXT), (PFN_vkVoidFunction)vkCmdSetFrontFaceEXT, 257, false
	    },
	{ "vkCmdSetLineRasterizationModeEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetLineRasterizationModeEXT),
	    (PFN_vkVoidFunction)vkCmdSetLineRasterizationModeEXT, 259, false },
	{ "vkCmdSetLineStipple", DEVICE, offsetof(struct device_calls,
	    CmdSetLineStipple), (PFN_vkVoidFunction)vkCmdSetLineStipple, 261, false
	    },
	{ "vkCmdSetLineStippleEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetLineStippleEXT), (PFN_vkVoidFunction)vkCmdSetLineStippleEXT, 263,
	    false },
	{ "vkCmdSetLineStippleEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetLineStippleEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetLineStippleEnableEXT, 262, false },
	{ "vkCmdSetLineStippleKHR", DEVICE, offsetof(struct device_calls,
	    CmdSetLineStippleKHR), (PFN_vkVoidFunction)vkCmdSetLineStippleKHR, 260,
	    false },
	{ "vkCmdSetLineWidth", DEVICE, offsetof(struct device_calls, CmdSetLineWidth),
	    (PFN_vkVoidFunction)vkCmdSetLineWidth, 264, false },
	{ "vkCmdSetLogicOpEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetLogicOpEXT), (PFN_vkVoidFunction)vkCmdSetLogicOpEXT, 265, false
	    },
	{ "vkCmdSetLogicOpEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetLogicOpEnableEXT), (PFN_vkVoidFunction)vkCmdSetLogicOpEnableEXT,
	    266, false },
	{ "vkCmdSetPatchControlPointsEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetPatchControlPointsEXT),
	    (PFN_vkVoidFunction)vkCmdSetPatchControlPointsEXT, 267, false },
	{ "vkCmdSetPerformanceMarkerINTEL", DEVICE, offsetof(struct device_calls,
	    CmdSetPerformanceMarkerINTEL),
	    (PFN_vkVoidFunction)vkCmdSetPerformanceMarkerINTEL, 268, false },
	{ "vkCmdSetPerformanceOverrideINTEL", DEVICE, offsetof(struct device_calls,
	    CmdSetPerformanceOverrideINTEL),
	    (PFN_vkVoidFunction)vkCmdSetPerformanceOverrideINTEL, 269, false },
	{ "vkCmdSetPerformanceStreamMarkerINTEL", DEVICE, offsetof(struct
	    device_calls, CmdSetPerformanceStreamMarkerINTEL),
	    (PFN_vkVoidFunction)vkCmdSetPerformanceStreamMarkerINTEL, 270, false
	    },
	{ "vkCmdSetPolygonModeEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetPolygonModeEXT), (PFN_vkVoidFunction)vkCmdSetPolygonModeEXT, 271,
	    false },
	{ "vkCmdSetPrimitiveRestartEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetPrimitiveRestartEnable),
	    (PFN_vkVoidFunction)vkCmdSetPrimitiveRestartEnable, 273, false },
	{ "vkCmdSetPrimitiveRestartEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetPrimitiveRestartEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetPrimitiveRestartEnableEXT, 272, false },
	{ "vkCmdSetPrimitiveRestartIndexEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetPrimitiveRestartIndexEXT),
	    (PFN_vkVoidFunction)vkCmdSetPrimitiveRestartIndexEXT, 274, false },
	{ "vkCmdSetPrimitiveTopology", DEVICE, offsetof(struct device_calls,
	    CmdSetPrimitiveTopology), (PFN_vkVoidFunction)vkCmdSetPrimitiveTopology,
	    276, false },
	{ "vkCmdSetPrimitiveTopologyEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetPrimitiveTopologyEXT),
	    (PFN_vkVoidFunction)vkCmdSetPrimitiveTopologyEXT, 275, false },
	{ "vkCmdSetProvokingVertexModeEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetProvokingVertexModeEXT),
	    (PFN_vkVoidFunction)vkCmdSetProvokingVertexModeEXT, 277, false },
	{ "vkCmdSetRasterizationSamplesEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetRasterizationSamplesEXT),
	    (PFN_vkVoidFunction)vkCmdSetRasterizationSamplesEXT, 278, false },
	{ "vkCmdSetRasterizationStreamEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetRasterizationStreamEXT),
	    (PFN_vkVoidFunction)vkCmdSetRasterizationStreamEXT, 279, false },
	{ "vkCmdSetRasterizerDiscardEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetRasterizerDiscardEnable),
	    (PFN_vkVoidFunction)vkCmdSetRasterizerDiscardEnable, 281, false },
	{ "vkCmdSetRasterizerDiscardEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetRasterizerDiscardEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetRasterizerDiscardEnableEXT, 280, false
	    },
	{ "vkCmdSetRayTracingPipelineStackSizeKHR", DEVICE, offsetof(struct
	    device_calls, CmdSetRayTracingPipelineStackSizeKHR),
	    (PFN_vkVoidFunction)vkCmdSetRayTracingPipelineStackSizeKHR, 282, false
	    },
	{ "vkCmdSetRenderingAttachmentLocations", DEVICE, offsetof(struct
	    device_calls, CmdSetRenderingAttachmentLocations),
	    (PFN_vkVoidFunction)vkCmdSetRenderingAttachmentLocations, 284, false
	    },
	{ "vkCmdSetRenderingAttachmentLocationsKHR", DEVICE, offsetof(struct
	    device_calls, CmdSetRenderingAttachmentLocationsKHR),
	    (PFN_vkVoidFunction)vkCmdSetRenderingAttachmentLocationsKHR, 283, false
	    },
	{ "vkCmdSetRenderingInputAttachmentIndices", DEVICE, offsetof(struct
	    device_calls, CmdSetRenderingInputAttachmentIndices),
	    (PFN_vkVoidFunction)vkCmdSetRenderingInputAttachmentIndices, 286, false
	    },
	{ "vkCmdSetRenderingInputAttachmentIndicesKHR", DEVICE, offsetof(struct
	    device_calls, CmdSetRenderingInputAttachmentIndicesKHR),
	    (PFN_vkVoidFunction)vkCmdSetRenderingInputAttachmentIndicesKHR, 285, false
	    },
	{ "vkCmdSetRepresentativeFragmentTestEnableNV", DEVICE, offsetof(struct
	    device_calls, CmdSetRepresentativeFragmentTestEnableNV),
	    (PFN_vkVoidFunction)vkCmdSetRepresentativeFragmentTestEnableNV, 287, false
	    },
	{ "vkCmdSetSampleLocationsEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetSampleLocationsEXT), (PFN_vkVoidFunction)vkCmdSetSampleLocationsEXT,
	    288, false },
	{ "vkCmdSetSampleLocationsEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetSampleLocationsEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetSampleLocationsEnableEXT, 289, false },
	{ "vkCmdSetSampleMaskEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetSampleMaskEXT), (PFN_vkVoidFunction)vkCmdSetSampleMaskEXT, 290,
	    false },
	{ "vkCmdSetScissor", DEVICE, offsetof(struct device_calls, CmdSetScissor),
	    (PFN_vkVoidFunction)vkCmdSetScissor, 291, false },
	{ "vkCmdSetScissorWithCount", DEVICE, offsetof(struct device_calls,
	    CmdSetScissorWithCount), (PFN_vkVoidFunction)vkCmdSetScissorWithCount,
	    293, false },
	{ "vkCmdSetScissorWithCountEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetScissorWithCountEXT),
	    (PFN_vkVoidFunction)vkCmdSetScissorWithCountEXT, 292, false },
	{ "vkCmdSetShadingRateImageEnableNV", DEVICE, offsetof(struct device_calls,
	    CmdSetShadingRateImageEnableNV),
	    (PFN_vkVoidFunction)vkCmdSetShadingRateImageEnableNV, 294, false },
	{ "vkCmdSetStencilCompareMask", DEVICE, offsetof(struct device_calls,
	    CmdSetStencilCompareMask), (PFN_vkVoidFunction)vkCmdSetStencilCompareMask,
	    295, false },
	{ "vkCmdSetStencilOp", DEVICE, offsetof(struct device_calls, CmdSetStencilOp),
	    (PFN_vkVoidFunction)vkCmdSetStencilOp, 297, false },
	{ "vkCmdSetStencilOpEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetStencilOpEXT), (PFN_vkVoidFunction)vkCmdSetStencilOpEXT, 296, false
	    },
	{ "vkCmdSetStencilReference", DEVICE, offsetof(struct device_calls,
	    CmdSetStencilReference), (PFN_vkVoidFunction)vkCmdSetStencilReference,
	    298, false },
	{ "vkCmdSetStencilTestEnable", DEVICE, offsetof(struct device_calls,
	    CmdSetStencilTestEnable), (PFN_vkVoidFunction)vkCmdSetStencilTestEnable,
	    300, false },
	{ "vkCmdSetStencilTestEnableEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetStencilTestEnableEXT),
	    (PFN_vkVoidFunction)vkCmdSetStencilTestEnableEXT, 299, false },
	{ "vkCmdSetStencilWriteMask", DEVICE, offsetof(struct device_calls,
	    CmdSetStencilWriteMask), (PFN_vkVoidFunction)vkCmdSetStencilWriteMask,
	    301, false },
	{ "vkCmdSetTessellationDomainOriginEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetTessellationDomainOriginEXT),
	    (PFN_vkVoidFunction)vkCmdSetTessellationDomainOriginEXT, 302, false
	    },
	{ "vkCmdSetVertexInputEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetVertexInputEXT), (PFN_vkVoidFunction)vkCmdSetVertexInputEXT, 303,
	    false },
	{ "vkCmdSetViewport", DEVICE, offsetof(struct device_calls, CmdSetViewport),
	    (PFN_vkVoidFunction)vkCmdSetViewport, 304, false },
	{ "vkCmdSetViewportShadingRatePaletteNV", DEVICE, offsetof(struct
	    device_calls, CmdSetViewportShadingRatePaletteNV),
	    (PFN_vkVoidFunction)vkCmdSetViewportShadingRatePaletteNV, 305, false
	    },
	{ "vkCmdSetViewportSwizzleNV", DEVICE, offsetof(struct device_calls,
	    CmdSetViewportSwizzleNV), (PFN_vkVoidFunction)vkCmdSetViewportSwizzleNV,
	    306, false },
	{ "vkCmdSetViewportWScalingEnableNV", DEVICE, offsetof(struct device_calls,
	    CmdSetViewportWScalingEnableNV),
	    (PFN_vkVoidFunction)vkCmdSetViewportWScalingEnableNV, 307, false },
	{ "vkCmdSetViewportWScalingNV", DEVICE, offsetof(struct device_calls,
	    CmdSetViewportWScalingNV), (PFN_vkVoidFunction)vkCmdSetViewportWScalingNV,
	    308, false },
	{ "vkCmdSetViewportWithCount", DEVICE, offsetof(struct device_calls,
	    CmdSetViewportWithCount), (PFN_vkVoidFunction)vkCmdSetViewportWithCount,
	    310, false },
	{ "vkCmdSetViewportWithCountEXT", DEVICE, offsetof(struct device_calls,
	    CmdSetViewportWithCountEXT),
	    (PFN_vkVoidFunction)vkCmdSetViewportWithCountEXT, 309, false },
	{ "vkCmdSubpassShadingHUAWEI", DEVICE, offsetof(struct device_calls,
	    CmdSubpassShadingHUAWEI), (PFN_vkVoidFunction)vkCmdSubpassShadingHUAWEI,
	    311, false },
	{ "vkCmdTraceRaysIndirect2KHR", DEVICE, offsetof(struct device_calls,
	    CmdTraceRaysIndirect2KHR), (PFN_vkVoidFunction)vkCmdTraceRaysIndirect2KHR,
	    312, false },
	{ "vkCmdTraceRaysIndirectKHR", DEVICE, offsetof(struct device_calls,
	    CmdTraceRaysIndirectKHR), (PFN_vkVoidFunction)vkCmdTraceRaysIndirectKHR,
	    313, false },
	{ "vkCmdTraceRaysKHR", DEVICE, offsetof(struct device_calls, CmdTraceRaysKHR),
	    (PFN_vkVoidFunction)vkCmdTraceRaysKHR, 314, false },
	{ "vkCmdTraceRaysNV", DEVICE, offsetof(struct device_calls, CmdTraceRaysNV),
	    (PFN_vkVoidFunction)vkCmdTraceRaysNV, 315, false },
	{ "vkCmdUpdateBuffer", DEVICE, offsetof(struct device_calls, CmdUpdateBuffer),
	    (PFN_vkVoidFunction)vkCmdUpdateBuffer, 316, false },
	{ "vkCmdUpdateMemoryKHR", DEVICE, offsetof(struct device_calls,
	    CmdUpdateMemoryKHR), (PFN_vkVoidFunction)vkCmdUpdateMemoryKHR, 317, false
	    },
	{ "vkCmdUpdatePipelineIndirectBufferNV", DEVICE, offsetof(struct device_calls,
	    CmdUpdatePipelineIndirectBufferNV),
	    (PFN_vkVoidFunction)vkCmdUpdatePipelineIndirectBufferNV, 318, false
	    },
	{ "vkCmdWaitEvents", DEVICE, offsetof(struct device_calls, CmdWaitEvents),
	    (PFN_vkVoidFunction)vkCmdWaitEvents, 319, false },
	{ "vkCmdWaitEvents2", DEVICE, offsetof(struct device_calls, CmdWaitEvents2),
	    (PFN_vkVoidFunction)vkCmdWaitEvents2, 321, false },
	{ "vkCmdWaitEvents2KHR", DEVICE, offsetof(struct device_calls,
	    CmdWaitEvents2KHR), (PFN_vkVoidFunction)vkCmdWaitEvents2KHR, 320, false
	    },
	{ "vkCmdWriteAccelerationStructuresPropertiesKHR", DEVICE, offsetof(struct
	    device_calls, CmdWriteAccelerationStructuresPropertiesKHR),
	    (PFN_vkVoidFunction)vkCmdWriteAccelerationStructuresPropertiesKHR, 322,
	    false },
	{ "vkCmdWriteAccelerationStructuresPropertiesNV", DEVICE, offsetof(struct
	    device_calls, CmdWriteAccelerationStructuresPropertiesNV),
	    (PFN_vkVoidFunction)vkCmdWriteAccelerationStructuresPropertiesNV, 323,
	    false },
	{ "vkCmdWriteBufferMarker2AMD", DEVICE, offsetof(struct device_calls,
	    CmdWriteBufferMarker2AMD), (PFN_vkVoidFunction)vkCmdWriteBufferMarker2AMD,
	    324, false },
	{ "vkCmdWriteBufferMarkerAMD", DEVICE, offsetof(struct device_calls,
	    CmdWriteBufferMarkerAMD), (PFN_vkVoidFunction)vkCmdWriteBufferMarkerAMD,
	    325, false },
	{ "vkCmdWriteMarkerToMemoryAMD", DEVICE, offsetof(struct device_calls,
	    CmdWriteMarkerToMemoryAMD),
	    (PFN_vkVoidFunction)vkCmdWriteMarkerToMemoryAMD, 326, false },
	{ "vkCmdWriteMicromapsPropertiesEXT", DEVICE, offsetof(struct device_calls,
	    CmdWriteMicromapsPropertiesEXT),
	    (PFN_vkVoidFunction)vkCmdWriteMicromapsPropertiesEXT, 327, false },
	{ "vkCmdWriteTimestamp", DEVICE, offsetof(struct device_calls,
	    CmdWriteTimestamp), (PFN_vkVoidFunction)vkCmdWriteTimestamp, 328, false
	    },
	{ "vkCmdWriteTimestamp2", DEVICE, offsetof(struct device_calls,
	    CmdWriteTimestamp2), (PFN_vkVoidFunction)vkCmdWriteTimestamp2, 330, false
	    },
	{ "vkCmdWriteTimestamp2KHR", DEVICE, offsetof(struct device_calls,
	    CmdWriteTimestamp2KHR), (PFN_vkVoidFunction)vkCmdWriteTimestamp2KHR, 329,
	    false },
	{ "vkCompileDeferredNV", DEVICE, offsetof(struct device_calls,
	    CompileDeferredNV), (PFN_vkVoidFunction)vkCompileDeferredNV, 331, false
	    },
	{ "vkConvertCooperativeVectorMatrixEXT", DEVICE, offsetof(struct device_calls,
	    ConvertCooperativeVectorMatrixEXT),
	    (PFN_vkVoidFunction)vkConvertCooperativeVectorMatrixEXT, 333, false
	    },
	{ "vkConvertCooperativeVectorMatrixNV", DEVICE, offsetof(struct device_calls,
	    ConvertCooperativeVectorMatrixNV),
	    (PFN_vkVoidFunction)vkConvertCooperativeVectorMatrixNV, 332, false
	    },
	{ "vkCopyAccelerationStructureKHR", DEVICE, offsetof(struct device_calls,
	    CopyAccelerationStructureKHR),
	    (PFN_vkVoidFunction)vkCopyAccelerationStructureKHR, 334, false },
	{ "vkCopyAccelerationStructureToMemoryKHR", DEVICE, offsetof(struct
	    device_calls, CopyAccelerationStructureToMemoryKHR),
	    (PFN_vkVoidFunction)vkCopyAccelerationStructureToMemoryKHR, 335, false
	    },
	{ "vkCopyImageToImage", DEVICE, offsetof(struct device_calls,
	    CopyImageToImage), (PFN_vkVoidFunction)vkCopyImageToImage, 337, false
	    },
	{ "vkCopyImageToImageEXT", DEVICE, offsetof(struct device_calls,
	    CopyImageToImageEXT), (PFN_vkVoidFunction)vkCopyImageToImageEXT, 336,
	    false },
	{ "vkCopyImageToMemory", DEVICE, offsetof(struct device_calls,
	    CopyImageToMemory), (PFN_vkVoidFunction)vkCopyImageToMemory, 339, false
	    },
	{ "vkCopyImageToMemoryEXT", DEVICE, offsetof(struct device_calls,
	    CopyImageToMemoryEXT), (PFN_vkVoidFunction)vkCopyImageToMemoryEXT, 338,
	    false },
	{ "vkCopyMemoryToAccelerationStructureKHR", DEVICE, offsetof(struct
	    device_calls, CopyMemoryToAccelerationStructureKHR),
	    (PFN_vkVoidFunction)vkCopyMemoryToAccelerationStructureKHR, 340, false
	    },
	{ "vkCopyMemoryToImage", DEVICE, offsetof(struct device_calls,
	    CopyMemoryToImage), (PFN_vkVoidFunction)vkCopyMemoryToImage, 342, false
	    },
	{ "vkCopyMemoryToImageEXT", DEVICE, offsetof(struct device_calls,
	    CopyMemoryToImageEXT), (PFN_vkVoidFunction)vkCopyMemoryToImageEXT, 341,
	    false },
	{ "vkCopyMemoryToMicromapEXT", DEVICE, offsetof(struct device_calls,
	    CopyMemoryToMicromapEXT), (PFN_vkVoidFunction)vkCopyMemoryToMicromapEXT,
	    343, false },
	{ "vkCopyMicromapEXT", DEVICE, offsetof(struct device_calls, CopyMicromapEXT),
	    (PFN_vkVoidFunction)vkCopyMicromapEXT, 344, false },
	{ "vkCopyMicromapToMemoryEXT", DEVICE, offsetof(struct device_calls,
	    CopyMicromapToMemoryEXT), (PFN_vkVoidFunction)vkCopyMicromapToMemoryEXT,
	    345, false },
	{ "vkCreateAccelerationStructure2KHR", DEVICE, offsetof(struct device_calls,
	    CreateAccelerationStructure2KHR),
	    (PFN_vkVoidFunction)vkCreateAccelerationStructure2KHR, 346, false },
	{ "vkCreateAccelerationStructureKHR", DEVICE, offsetof(struct device_calls,
	    CreateAccelerationStructureKHR),
	    (PFN_vkVoidFunction)vkCreateAccelerationStructureKHR, 347, false },
	{ "vkCreateAccelerationStructureNV", DEVICE, offsetof(struct device_calls,
	    CreateAccelerationStructureNV),
	    (PFN_vkVoidFunction)vkCreateAccelerationStructureNV, 348, false },
	{ "vkCreateBuffer", DEVICE, offsetof(struct device_calls, CreateBuffer),
	    (PFN_vkVoidFunction)vkCreateBuffer, 349, false },
	{ "vkCreateBufferView", DEVICE, offsetof(struct device_calls,
	    CreateBufferView), (PFN_vkVoidFunction)vkCreateBufferView, 350, false
	    },
	{ "vkCreateCommandPool", DEVICE, offsetof(struct device_calls,
	    CreateCommandPool), (PFN_vkVoidFunction)vkCreateCommandPool, 351, false
	    },
	{ "vkCreateComputePipelines", DEVICE, offsetof(struct device_calls,
	    CreateComputePipelines), (PFN_vkVoidFunction)vkCreateComputePipelines,
	    352, false },
	{ "vkCreateCuFunctionNVX", DEVICE, offsetof(struct device_calls,
	    CreateCuFunctionNVX), (PFN_vkVoidFunction)vkCreateCuFunctionNVX, 353,
	    false },
	{ "vkCreateCuModuleNVX", DEVICE, offsetof(struct device_calls,
	    CreateCuModuleNVX), (PFN_vkVoidFunction)vkCreateCuModuleNVX, 354, false
	    },
	{ "vkCreateDataGraphPipelineSessionARM", DEVICE, offsetof(struct device_calls,
	    CreateDataGraphPipelineSessionARM),
	    (PFN_vkVoidFunction)vkCreateDataGraphPipelineSessionARM, 355, false
	    },
	{ "vkCreateDataGraphPipelinesARM", DEVICE, offsetof(struct device_calls,
	    CreateDataGraphPipelinesARM),
	    (PFN_vkVoidFunction)vkCreateDataGraphPipelinesARM, 356, false },
	{ "vkCreateDebugReportCallbackEXT", INSTANCE, offsetof(struct driver_calls,
	    CreateDebugReportCallbackEXT),
	    (PFN_vkVoidFunction)vkCreateDebugReportCallbackEXT, 357, true },
	{ "vkCreateDebugUtilsMessengerEXT", INSTANCE, offsetof(struct driver_calls,
	    CreateDebugUtilsMessengerEXT),
	    (PFN_vkVoidFunction)vkCreateDebugUtilsMessengerEXT, 358, true },
	{ "vkCreateDeferredOperationKHR", DEVICE, offsetof(struct device_calls,
	    CreateDeferredOperationKHR),
	    (PFN_vkVoidFunction)vkCreateDeferredOperationKHR, 359, false },
	{ "vkCreateDescriptorPool", DEVICE, offsetof(struct device_calls,
	    CreateDescriptorPool), (PFN_vkVoidFunction)vkCreateDescriptorPool, 360,
	    false },
	{ "vkCreateDescriptorSetLayout", DEVICE, offsetof(struct device_calls,
	    CreateDescriptorSetLayout),
	    (PFN_vkVoidFunction)vkCreateDescriptorSetLayout, 361, false },
	{ "vkCreateDescriptorUpdateTemplate", DEVICE, offsetof(struct device_calls,
	    CreateDescriptorUpdateTemplate),
	    (PFN_vkVoidFunction)vkCreateDescriptorUpdateTemplate, 363, false },
	{ "vkCreateDescriptorUpdateTemplateKHR", DEVICE, offsetof(struct device_calls,
	    CreateDescriptorUpdateTemplateKHR),
	    (PFN_vkVoidFunction)vkCreateDescriptorUpdateTemplateKHR, 362, false
	    },
	{ "vkCreateDevice", PHYSICAL, offsetof(struct driver_calls, CreateDevice),
	    (PFN_vkVoidFunction)vkCreateDevice, 364, true },
	{ "vkCreateDisplayModeKHR", PHYSICAL, offsetof(struct driver_calls,
	    CreateDisplayModeKHR), (PFN_vkVoidFunction)vkCreateDisplayModeKHR, 365,
	    false },
	{ "vkCreateDisplayPlaneSurfaceKHR", INSTANCE, offsetof(struct driver_calls,
	    CreateDisplayPlaneSurfaceKHR),
	    (PFN_vkVoidFunction)vkCreateDisplayPlaneSurfaceKHR, 366, false },
	{ "vkCreateEvent", DEVICE, offsetof(struct device_calls, CreateEvent),
	    (PFN_vkVoidFunction)vkCreateEvent, 367, false },
	{ "vkCreateExternalComputeQueueNV", DEVICE, offsetof(struct device_calls,
	    CreateExternalComputeQueueNV),
	    (PFN_vkVoidFunction)vkCreateExternalComputeQueueNV, 368, true },
	{ "vkCreateFence", DEVICE, offsetof(struct device_calls, CreateFence),
	    (PFN_vkVoidFunction)vkCreateFence, 369, false },
	{ "vkCreateFramebuffer", DEVICE, offsetof(struct device_calls,
	    CreateFramebuffer), (PFN_vkVoidFunction)vkCreateFramebuffer, 370, false
	    },
	{ "vkCreateGpaSessionAMD", DEVICE, offsetof(struct device_calls,
	    CreateGpaSessionAMD), (PFN_vkVoidFunction)vkCreateGpaSessionAMD, 371,
	    false },
	{ "vkCreateGraphicsPipelines", DEVICE, offsetof(struct device_calls,
	    CreateGraphicsPipelines), (PFN_vkVoidFunction)vkCreateGraphicsPipelines,
	    372, false },
	{ "vkCreateHeadlessSurfaceEXT", INSTANCE, offsetof(struct driver_calls,
	    CreateHeadlessSurfaceEXT), (PFN_vkVoidFunction)vkCreateHeadlessSurfaceEXT,
	    373, false },
	{ "vkCreateImage", DEVICE, offsetof(struct device_calls, CreateImage),
	    (PFN_vkVoidFunction)vkCreateImage, 374, false },
	{ "vkCreateImageView", DEVICE, offsetof(struct device_calls, CreateImageView),
	    (PFN_vkVoidFunction)vkCreateImageView, 375, false },
	{ "vkCreateIndirectCommandsLayoutEXT", DEVICE, offsetof(struct device_calls,
	    CreateIndirectCommandsLayoutEXT),
	    (PFN_vkVoidFunction)vkCreateIndirectCommandsLayoutEXT, 376, false },
	{ "vkCreateIndirectCommandsLayoutNV", DEVICE, offsetof(struct device_calls,
	    CreateIndirectCommandsLayoutNV),
	    (PFN_vkVoidFunction)vkCreateIndirectCommandsLayoutNV, 377, false },
	{ "vkCreateIndirectExecutionSetEXT", DEVICE, offsetof(struct device_calls,
	    CreateIndirectExecutionSetEXT),
	    (PFN_vkVoidFunction)vkCreateIndirectExecutionSetEXT, 378, false },
	{ "vkCreateInstance", GLOBAL, 0, (PFN_vkVoidFunction)vkCreateInstance, 379,
	    true },
	{ "vkCreateMicromapEXT", DEVICE, offsetof(struct device_calls,
	    CreateMicromapEXT), (PFN_vkVoidFunction)vkCreateMicromapEXT, 380, false
	    },
	{ "vkCreateOpticalFlowSessionNV", DEVICE, offsetof(struct device_calls,
	    CreateOpticalFlowSessionNV),
	    (PFN_vkVoidFunction)vkCreateOpticalFlowSessionNV, 381, false },
	{ "vkCreatePipelineBinariesKHR", DEVICE, offsetof(struct device_calls,
	    CreatePipelineBinariesKHR),
	    (PFN_vkVoidFunction)vkCreatePipelineBinariesKHR, 382, false },
	{ "vkCreatePipelineCache", DEVICE, offsetof(struct device_calls,
	    CreatePipelineCache), (PFN_vkVoidFunction)vkCreatePipelineCache, 383,
	    false },
	{ "vkCreatePipelineLayout", DEVICE, offsetof(struct device_calls,
	    CreatePipelineLayout), (PFN_vkVoidFunction)vkCreatePipelineLayout, 384,
	    false },
	{ "vkCreatePrivateDataSlot", DEVICE, offsetof(struct device_calls,
	    CreatePrivateDataSlot), (PFN_vkVoidFunction)vkCreatePrivateDataSlot, 386,
	    false },
	{ "vkCreatePrivateDataSlotEXT", DEVICE, offsetof(struct device_calls,
	    CreatePrivateDataSlotEXT), (PFN_vkVoidFunction)vkCreatePrivateDataSlotEXT,
	    385, false },
	{ "vkCreateQueryPool", DEVICE, offsetof(struct device_calls, CreateQueryPool),
	    (PFN_vkVoidFunction)vkCreateQueryPool, 387, false },
	{ "vkCreateRayTracingPipelinesKHR", DEVICE, offsetof(struct device_calls,
	    CreateRayTracingPipelinesKHR),
	    (PFN_vkVoidFunction)vkCreateRayTracingPipelinesKHR, 388, false },
	{ "vkCreateRayTracingPipelinesNV", DEVICE, offsetof(struct device_calls,
	    CreateRayTracingPipelinesNV),
	    (PFN_vkVoidFunction)vkCreateRayTracingPipelinesNV, 389, false },
	{ "vkCreateRenderPass", DEVICE, offsetof(struct device_calls,
	    CreateRenderPass), (PFN_vkVoidFunction)vkCreateRenderPass, 390, false
	    },
	{ "vkCreateRenderPass2", DEVICE, offsetof(struct device_calls,
	    CreateRenderPass2), (PFN_vkVoidFunction)vkCreateRenderPass2, 392, false
	    },
	{ "vkCreateRenderPass2KHR", DEVICE, offsetof(struct device_calls,
	    CreateRenderPass2KHR), (PFN_vkVoidFunction)vkCreateRenderPass2KHR, 391,
	    false },
	{ "vkCreateSampler", DEVICE, offsetof(struct device_calls, CreateSampler),
	    (PFN_vkVoidFunction)vkCreateSampler, 393, false },
	{ "vkCreateSamplerYcbcrConversion", DEVICE, offsetof(struct device_calls,
	    CreateSamplerYcbcrConversion),
	    (PFN_vkVoidFunction)vkCreateSamplerYcbcrConversion, 395, false },
	{ "vkCreateSamplerYcbcrConversionKHR", DEVICE, offsetof(struct device_calls,
	    CreateSamplerYcbcrConversionKHR),
	    (PFN_vkVoidFunction)vkCreateSamplerYcbcrConversionKHR, 394, false },
	{ "vkCreateSemaphore", DEVICE, offsetof(struct device_calls, CreateSemaphore),
	    (PFN_vkVoidFunction)vkCreateSemaphore, 396, false },
	{ "vkCreateShaderInstrumentationARM", DEVICE, offsetof(struct device_calls,
	    CreateShaderInstrumentationARM),
	    (PFN_vkVoidFunction)vkCreateShaderInstrumentationARM, 397, false },
	{ "vkCreateShaderModule", DEVICE, offsetof(struct device_calls,
	    CreateShaderModule), (PFN_vkVoidFunction)vkCreateShaderModule, 398, false
	    },
	{ "vkCreateShadersEXT", DEVICE, offsetof(struct device_calls,
	    CreateShadersEXT), (PFN_vkVoidFunction)vkCreateShadersEXT, 399, false
	    },
	{ "vkCreateSharedSwapchainsKHR", DEVICE, offsetof(struct device_calls,
	    CreateSharedSwapchainsKHR),
	    (PFN_vkVoidFunction)vkCreateSharedSwapchainsKHR, 400, true },
	{ "vkCreateSwapchainKHR", DEVICE, offsetof(struct device_calls,
	    CreateSwapchainKHR), (PFN_vkVoidFunction)vkCreateSwapchainKHR, 401, true
	    },
	{ "vkCreateTensorARM", DEVICE, offsetof(struct device_calls, CreateTensorARM),
	    (PFN_vkVoidFunction)vkCreateTensorARM, 402, false },
	{ "vkCreateTensorViewARM", DEVICE, offsetof(struct device_calls,
	    CreateTensorViewARM), (PFN_vkVoidFunction)vkCreateTensorViewARM, 403,
	    false },
	{ "vkCreateValidationCacheEXT", DEVICE, offsetof(struct device_calls,
	    CreateValidationCacheEXT), (PFN_vkVoidFunction)vkCreateValidationCacheEXT,
	    404, false },
	{ "vkCreateWaylandSurfaceKHR", INSTANCE, offsetof(struct driver_calls,
	    CreateWaylandSurfaceKHR), (PFN_vkVoidFunction)vkCreateWaylandSurfaceKHR,
	    405, false },
	{ "vkCreateXcbSurfaceKHR", INSTANCE, offsetof(struct driver_calls,
	    CreateXcbSurfaceKHR), (PFN_vkVoidFunction)vkCreateXcbSurfaceKHR, 406,
	    false },
	{ "vkCreateXlibSurfaceKHR", INSTANCE, offsetof(struct driver_calls,
	    CreateXlibSurfaceKHR), (PFN_vkVoidFunction)vkCreateXlibSurfaceKHR, 407,
	    false },
	{ "vkDebugMarkerSetObjectNameEXT", DEVICE, offsetof(struct device_calls,
	    DebugMarkerSetObjectNameEXT),
	    (PFN_vkVoidFunction)vkDebugMarkerSetObjectNameEXT, 408, true },
	{ "vkDebugMarkerSetObjectTagEXT", DEVICE, offsetof(struct device_calls,
	    DebugMarkerSetObjectTagEXT),
	    (PFN_vkVoidFunction)vkDebugMarkerSetObjectTagEXT, 409, true },
	{ "vkDebugReportMessageEXT", INSTANCE, offsetof(struct driver_calls,
	    DebugReportMessageEXT), (PFN_vkVoidFunction)vkDebugReportMessageEXT, 410,
	    true },
	{ "vkDeferredOperationJoinKHR", DEVICE, offsetof(struct device_calls,
	    DeferredOperationJoinKHR), (PFN_vkVoidFunction)vkDeferredOperationJoinKHR,
	    411, false },
	{ "vkDestroyAccelerationStructureKHR", DEVICE, offsetof(struct device_calls,
	    DestroyAccelerationStructureKHR),
	    (PFN_vkVoidFunction)vkDestroyAccelerationStructureKHR, 412, false },
	{ "vkDestroyAccelerationStructureNV", DEVICE, offsetof(struct device_calls,
	    DestroyAccelerationStructureNV),
	    (PFN_vkVoidFunction)vkDestroyAccelerationStructureNV, 413, false },
	{ "vkDestroyBuffer", DEVICE, offsetof(struct device_calls, DestroyBuffer),
	    (PFN_vkVoidFunction)vkDestroyBuffer, 414, false },
	{ "vkDestroyBufferView", DEVICE, offsetof(struct device_calls,
	    DestroyBufferView), (PFN_vkVoidFunction)vkDestroyBufferView, 415, false
	    },
	{ "vkDestroyCommandPool", DEVICE, offsetof(struct device_calls,
	    DestroyCommandPool), (PFN_vkVoidFunction)vkDestroyCommandPool, 416, false
	    },
	{ "vkDestroyCuFunctionNVX", DEVICE, offsetof(struct device_calls,
	    DestroyCuFunctionNVX), (PFN_vkVoidFunction)vkDestroyCuFunctionNVX, 417,
	    false },
	{ "vkDestroyCuModuleNVX", DEVICE, offsetof(struct device_calls,
	    DestroyCuModuleNVX), (PFN_vkVoidFunction)vkDestroyCuModuleNVX, 418, false
	    },
	{ "vkDestroyDataGraphPipelineSessionARM", DEVICE, offsetof(struct
	    device_calls, DestroyDataGraphPipelineSessionARM),
	    (PFN_vkVoidFunction)vkDestroyDataGraphPipelineSessionARM, 419, false
	    },
	{ "vkDestroyDebugReportCallbackEXT", INSTANCE, offsetof(struct driver_calls,
	    DestroyDebugReportCallbackEXT),
	    (PFN_vkVoidFunction)vkDestroyDebugReportCallbackEXT, 420, true },
	{ "vkDestroyDebugUtilsMessengerEXT", INSTANCE, offsetof(struct driver_calls,
	    DestroyDebugUtilsMessengerEXT),
	    (PFN_vkVoidFunction)vkDestroyDebugUtilsMessengerEXT, 421, true },
	{ "vkDestroyDeferredOperationKHR", DEVICE, offsetof(struct device_calls,
	    DestroyDeferredOperationKHR),
	    (PFN_vkVoidFunction)vkDestroyDeferredOperationKHR, 422, false },
	{ "vkDestroyDescriptorPool", DEVICE, offsetof(struct device_calls,
	    DestroyDescriptorPool), (PFN_vkVoidFunction)vkDestroyDescriptorPool, 423,
	    false },
	{ "vkDestroyDescriptorSetLayout", DEVICE, offsetof(struct device_calls,
	    DestroyDescriptorSetLayout),
	    (PFN_vkVoidFunction)vkDestroyDescriptorSetLayout, 424, false },
	{ "vkDestroyDescriptorUpdateTemplate", DEVICE, offsetof(struct device_calls,
	    DestroyDescriptorUpdateTemplate),
	    (PFN_vkVoidFunction)vkDestroyDescriptorUpdateTemplate, 426, false },
	{ "vkDestroyDescriptorUpdateTemplateKHR", DEVICE, offsetof(struct
	    device_calls, DestroyDescriptorUpdateTemplateKHR),
	    (PFN_vkVoidFunction)vkDestroyDescriptorUpdateTemplateKHR, 425, false
	    },
	{ "vkDestroyDevice", DEVICE, offsetof(struct device_calls, DestroyDevice),
	    (PFN_vkVoidFunction)vkDestroyDevice, 427, true },
	{ "vkDestroyEvent", DEVICE, offsetof(struct device_calls, DestroyEvent),
	    (PFN_vkVoidFunction)vkDestroyEvent, 428, false },
	{ "vkDestroyExternalComputeQueueNV", DEVICE, offsetof(struct device_calls,
	    DestroyExternalComputeQueueNV),
	    (PFN_vkVoidFunction)vkDestroyExternalComputeQueueNV, 429, false },
	{ "vkDestroyFence", DEVICE, offsetof(struct device_calls, DestroyFence),
	    (PFN_vkVoidFunction)vkDestroyFence, 430, false },
	{ "vkDestroyFramebuffer", DEVICE, offsetof(struct device_calls,
	    DestroyFramebuffer), (PFN_vkVoidFunction)vkDestroyFramebuffer, 431, false
	    },
	{ "vkDestroyGpaSessionAMD", DEVICE, offsetof(struct device_calls,
	    DestroyGpaSessionAMD), (PFN_vkVoidFunction)vkDestroyGpaSessionAMD, 432,
	    false },
	{ "vkDestroyImage", DEVICE, offsetof(struct device_calls, DestroyImage),
	    (PFN_vkVoidFunction)vkDestroyImage, 433, false },
	{ "vkDestroyImageView", DEVICE, offsetof(struct device_calls,
	    DestroyImageView), (PFN_vkVoidFunction)vkDestroyImageView, 434, false
	    },
	{ "vkDestroyIndirectCommandsLayoutEXT", DEVICE, offsetof(struct device_calls,
	    DestroyIndirectCommandsLayoutEXT),
	    (PFN_vkVoidFunction)vkDestroyIndirectCommandsLayoutEXT, 435, false
	    },
	{ "vkDestroyIndirectCommandsLayoutNV", DEVICE, offsetof(struct device_calls,
	    DestroyIndirectCommandsLayoutNV),
	    (PFN_vkVoidFunction)vkDestroyIndirectCommandsLayoutNV, 436, false },
	{ "vkDestroyIndirectExecutionSetEXT", DEVICE, offsetof(struct device_calls,
	    DestroyIndirectExecutionSetEXT),
	    (PFN_vkVoidFunction)vkDestroyIndirectExecutionSetEXT, 437, false },
	{ "vkDestroyInstance", INSTANCE, offsetof(struct driver_calls,
	    DestroyInstance), (PFN_vkVoidFunction)vkDestroyInstance, 438, true
	    },
	{ "vkDestroyMicromapEXT", DEVICE, offsetof(struct device_calls,
	    DestroyMicromapEXT), (PFN_vkVoidFunction)vkDestroyMicromapEXT, 439, false
	    },
	{ "vkDestroyOpticalFlowSessionNV", DEVICE, offsetof(struct device_calls,
	    DestroyOpticalFlowSessionNV),
	    (PFN_vkVoidFunction)vkDestroyOpticalFlowSessionNV, 440, false },
	{ "vkDestroyPipeline", DEVICE, offsetof(struct device_calls, DestroyPipeline),
	    (PFN_vkVoidFunction)vkDestroyPipeline, 441, false },
	{ "vkDestroyPipelineBinaryKHR", DEVICE, offsetof(struct device_calls,
	    DestroyPipelineBinaryKHR), (PFN_vkVoidFunction)vkDestroyPipelineBinaryKHR,
	    442, false },
	{ "vkDestroyPipelineCache", DEVICE, offsetof(struct device_calls,
	    DestroyPipelineCache), (PFN_vkVoidFunction)vkDestroyPipelineCache, 443,
	    false },
	{ "vkDestroyPipelineLayout", DEVICE, offsetof(struct device_calls,
	    DestroyPipelineLayout), (PFN_vkVoidFunction)vkDestroyPipelineLayout, 444,
	    false },
	{ "vkDestroyPrivateDataSlot", DEVICE, offsetof(struct device_calls,
	    DestroyPrivateDataSlot), (PFN_vkVoidFunction)vkDestroyPrivateDataSlot,
	    446, false },
	{ "vkDestroyPrivateDataSlotEXT", DEVICE, offsetof(struct device_calls,
	    DestroyPrivateDataSlotEXT),
	    (PFN_vkVoidFunction)vkDestroyPrivateDataSlotEXT, 445, false },
	{ "vkDestroyQueryPool", DEVICE, offsetof(struct device_calls,
	    DestroyQueryPool), (PFN_vkVoidFunction)vkDestroyQueryPool, 447, false
	    },
	{ "vkDestroyRenderPass", DEVICE, offsetof(struct device_calls,
	    DestroyRenderPass), (PFN_vkVoidFunction)vkDestroyRenderPass, 448, false
	    },
	{ "vkDestroySampler", DEVICE, offsetof(struct device_calls, DestroySampler),
	    (PFN_vkVoidFunction)vkDestroySampler, 449, false },
	{ "vkDestroySamplerYcbcrConversion", DEVICE, offsetof(struct device_calls,
	    DestroySamplerYcbcrConversion),
	    (PFN_vkVoidFunction)vkDestroySamplerYcbcrConversion, 451, false },
	{ "vkDestroySamplerYcbcrConversionKHR", DEVICE, offsetof(struct device_calls,
	    DestroySamplerYcbcrConversionKHR),
	    (PFN_vkVoidFunction)vkDestroySamplerYcbcrConversionKHR, 450, false
	    },
	{ "vkDestroySemaphore", DEVICE, offsetof(struct device_calls,
	    DestroySemaphore), (PFN_vkVoidFunction)vkDestroySemaphore, 452, false
	    },
	{ "vkDestroyShaderEXT", DEVICE, offsetof(struct device_calls,
	    DestroyShaderEXT), (PFN_vkVoidFunction)vkDestroyShaderEXT, 453, false
	    },
	{ "vkDestroyShaderInstrumentationARM", DEVICE, offsetof(struct device_calls,
	    DestroyShaderInstrumentationARM),
	    (PFN_vkVoidFunction)vkDestroyShaderInstrumentationARM, 454, false },
	{ "vkDestroyShaderModule", DEVICE, offsetof(struct device_calls,
	    DestroyShaderModule), (PFN_vkVoidFunction)vkDestroyShaderModule, 455,
	    false },
	{ "vkDestroySurfaceKHR", INSTANCE, offsetof(struct driver_calls,
	    DestroySurfaceKHR), (PFN_vkVoidFunction)vkDestroySurfaceKHR, 456, true
	    },
	{ "vkDestroySwapchainKHR", DEVICE, offsetof(struct device_calls,
	    DestroySwapchainKHR), (PFN_vkVoidFunction)vkDestroySwapchainKHR, 457,
	    false },
	{ "vkDestroyTensorARM", DEVICE, offsetof(struct device_calls,
	    DestroyTensorARM), (PFN_vkVoidFunction)vkDestroyTensorARM, 458, false
	    },
	{ "vkDestroyTensorViewARM", DEVICE, offsetof(struct device_calls,
	    DestroyTensorViewARM), (PFN_vkVoidFunction)vkDestroyTensorViewARM, 459,
	    false },
	{ "vkDestroyValidationCacheEXT", DEVICE, offsetof(struct device_calls,
	    DestroyValidationCacheEXT),
	    (PFN_vkVoidFunction)vkDestroyValidationCacheEXT, 460, false },
	{ "vkDeviceWaitIdle", DEVICE, offsetof(struct device_calls, DeviceWaitIdle),
	    (PFN_vkVoidFunction)vkDeviceWaitIdle, 461, false },
	{ "vkDisplayPowerControlEXT", DEVICE, offsetof(struct device_calls,
	    DisplayPowerControlEXT), (PFN_vkVoidFunction)vkDisplayPowerControlEXT,
	    462, false },
	{ "vkEndCommandBuffer", DEVICE, offsetof(struct device_calls,
	    EndCommandBuffer), (PFN_vkVoidFunction)vkEndCommandBuffer, 463, false
	    },
	{ "vkEnumerateDeviceExtensionProperties", PHYSICAL, offsetof(struct
	    driver_calls, EnumerateDeviceExtensionProperties),
	    (PFN_vkVoidFunction)vkEnumerateDeviceExtensionProperties, 464, true
	    },
	{ "vkEnumerateDeviceLayerProperties", PHYSICAL, offsetof(struct driver_calls,
	    EnumerateDeviceLayerProperties),
	    (PFN_vkVoidFunction)vkEnumerateDeviceLayerProperties, 465, true },
	{ "vkEnumerateInstanceExtensionProperties", GLOBAL, 0,
	    (PFN_vkVoidFunction)vkEnumerateInstanceExtensionProperties, 466, true
	    },
	{ "vkEnumerateInstanceLayerProperties", GLOBAL, 0,
	    (PFN_vkVoidFunction)vkEnumerateInstanceLayerProperties, 467, true },
	{ "vkEnumerateInstanceVersion", GLOBAL, 0,
	    (PFN_vkVoidFunction)vkEnumerateInstanceVersion, 468, true },
	{ "vkEnumeratePhysicalDeviceGroups", INSTANCE, offsetof(struct driver_calls,
	    EnumeratePhysicalDeviceGroups),
	    (PFN_vkVoidFunction)vkEnumeratePhysicalDeviceGroups, 470, true },
	{ "vkEnumeratePhysicalDeviceGroupsKHR", INSTANCE, offsetof(struct
	    driver_calls, EnumeratePhysicalDeviceGroupsKHR),
	    (PFN_vkVoidFunction)vkEnumeratePhysicalDeviceGroupsKHR, 469, true },
	{ "vkEnumeratePhysicalDeviceQueueFamilyPerformanceCountersByRegionARM",
	    PHYSICAL, offsetof(struct driver_calls,
	    EnumeratePhysicalDeviceQueueFamilyPerformanceCountersByRegionARM),
	    (PFN_vkVoidFunction)vkEnumeratePhysicalDeviceQueueFamilyPerformanceCountersByRegionARM, 471, false },
	{ "vkEnumeratePhysicalDeviceQueueFamilyPerformanceQueryCountersKHR", PHYSICAL,
	    offsetof(struct driver_calls,
	    EnumeratePhysicalDeviceQueueFamilyPerformanceQueryCountersKHR),
	    (PFN_vkVoidFunction)vkEnumeratePhysicalDeviceQueueFamilyPerformanceQueryCountersKHR, 472, false },
	{ "vkEnumeratePhysicalDeviceShaderInstrumentationMetricsARM", PHYSICAL,
	    offsetof(struct driver_calls,
	    EnumeratePhysicalDeviceShaderInstrumentationMetricsARM),
	    (PFN_vkVoidFunction)vkEnumeratePhysicalDeviceShaderInstrumentationMetricsARM, 473, false },
	{ "vkEnumeratePhysicalDevices", INSTANCE, offsetof(struct driver_calls,
	    EnumeratePhysicalDevices), (PFN_vkVoidFunction)vkEnumeratePhysicalDevices,
	    474, true },
	{ "vkFlushMappedMemoryRanges", DEVICE, offsetof(struct device_calls,
	    FlushMappedMemoryRanges), (PFN_vkVoidFunction)vkFlushMappedMemoryRanges,
	    475, false },
	{ "vkFreeCommandBuffers", DEVICE, offsetof(struct device_calls,
	    FreeCommandBuffers), (PFN_vkVoidFunction)vkFreeCommandBuffers, 476, false
	    },
	{ "vkFreeDescriptorSets", DEVICE, offsetof(struct device_calls,
	    FreeDescriptorSets), (PFN_vkVoidFunction)vkFreeDescriptorSets, 477, false
	    },
	{ "vkFreeMemory", DEVICE, offsetof(struct device_calls, FreeMemory),
	    (PFN_vkVoidFunction)vkFreeMemory, 478, false },
	{ "vkGetAccelerationStructureBuildSizesKHR", DEVICE, offsetof(struct
	    device_calls, GetAccelerationStructureBuildSizesKHR),
	    (PFN_vkVoidFunction)vkGetAccelerationStructureBuildSizesKHR, 479, false
	    },
	{ "vkGetAccelerationStructureDeviceAddressKHR", DEVICE, offsetof(struct
	    device_calls, GetAccelerationStructureDeviceAddressKHR),
	    (PFN_vkVoidFunction)vkGetAccelerationStructureDeviceAddressKHR, 480, false
	    },
	{ "vkGetAccelerationStructureHandleNV", DEVICE, offsetof(struct device_calls,
	    GetAccelerationStructureHandleNV),
	    (PFN_vkVoidFunction)vkGetAccelerationStructureHandleNV, 481, false
	    },
	{ "vkGetAccelerationStructureMemoryRequirementsNV", DEVICE, offsetof(struct
	    device_calls, GetAccelerationStructureMemoryRequirementsNV),
	    (PFN_vkVoidFunction)vkGetAccelerationStructureMemoryRequirementsNV, 482,
	    false },
	{ "vkGetAccelerationStructureOpaqueCaptureDescriptorDataEXT", DEVICE,
	    offsetof(struct device_calls,
	    GetAccelerationStructureOpaqueCaptureDescriptorDataEXT),
	    (PFN_vkVoidFunction)vkGetAccelerationStructureOpaqueCaptureDescriptorDataEXT, 483, false },
	{ "vkGetApplicationDriverStateDataNV", PHYSICAL, offsetof(struct driver_calls,
	    GetApplicationDriverStateDataNV),
	    (PFN_vkVoidFunction)vkGetApplicationDriverStateDataNV, 484, false },
	{ "vkGetBufferDeviceAddress", DEVICE, offsetof(struct device_calls,
	    GetBufferDeviceAddress), (PFN_vkVoidFunction)vkGetBufferDeviceAddress,
	    486, false },
	{ "vkGetBufferDeviceAddressEXT", DEVICE, offsetof(struct device_calls,
	    GetBufferDeviceAddressEXT),
	    (PFN_vkVoidFunction)vkGetBufferDeviceAddressEXT, 487, false },
	{ "vkGetBufferDeviceAddressKHR", DEVICE, offsetof(struct device_calls,
	    GetBufferDeviceAddressKHR),
	    (PFN_vkVoidFunction)vkGetBufferDeviceAddressKHR, 485, false },
	{ "vkGetBufferMemoryRequirements", DEVICE, offsetof(struct device_calls,
	    GetBufferMemoryRequirements),
	    (PFN_vkVoidFunction)vkGetBufferMemoryRequirements, 488, false },
	{ "vkGetBufferMemoryRequirements2", DEVICE, offsetof(struct device_calls,
	    GetBufferMemoryRequirements2),
	    (PFN_vkVoidFunction)vkGetBufferMemoryRequirements2, 490, false },
	{ "vkGetBufferMemoryRequirements2KHR", DEVICE, offsetof(struct device_calls,
	    GetBufferMemoryRequirements2KHR),
	    (PFN_vkVoidFunction)vkGetBufferMemoryRequirements2KHR, 489, false },
	{ "vkGetBufferOpaqueCaptureAddress", DEVICE, offsetof(struct device_calls,
	    GetBufferOpaqueCaptureAddress),
	    (PFN_vkVoidFunction)vkGetBufferOpaqueCaptureAddress, 492, false },
	{ "vkGetBufferOpaqueCaptureAddressKHR", DEVICE, offsetof(struct device_calls,
	    GetBufferOpaqueCaptureAddressKHR),
	    (PFN_vkVoidFunction)vkGetBufferOpaqueCaptureAddressKHR, 491, false
	    },
	{ "vkGetBufferOpaqueCaptureDescriptorDataEXT", DEVICE, offsetof(struct
	    device_calls, GetBufferOpaqueCaptureDescriptorDataEXT),
	    (PFN_vkVoidFunction)vkGetBufferOpaqueCaptureDescriptorDataEXT, 493, false
	    },
	{ "vkGetCalibratedTimestampsEXT", DEVICE, offsetof(struct device_calls,
	    GetCalibratedTimestampsEXT),
	    (PFN_vkVoidFunction)vkGetCalibratedTimestampsEXT, 495, false },
	{ "vkGetCalibratedTimestampsKHR", DEVICE, offsetof(struct device_calls,
	    GetCalibratedTimestampsKHR),
	    (PFN_vkVoidFunction)vkGetCalibratedTimestampsKHR, 494, false },
	{ "vkGetClusterAccelerationStructureBuildSizesNV", DEVICE, offsetof(struct
	    device_calls, GetClusterAccelerationStructureBuildSizesNV),
	    (PFN_vkVoidFunction)vkGetClusterAccelerationStructureBuildSizesNV, 496,
	    false },
	{ "vkGetCommandBufferInternalHandleNV", DEVICE, offsetof(struct device_calls,
	    GetCommandBufferInternalHandleNV),
	    (PFN_vkVoidFunction)vkGetCommandBufferInternalHandleNV, 497, false
	    },
	{ "vkGetDataGraphPipelineAvailablePropertiesARM", DEVICE, offsetof(struct
	    device_calls, GetDataGraphPipelineAvailablePropertiesARM),
	    (PFN_vkVoidFunction)vkGetDataGraphPipelineAvailablePropertiesARM, 498,
	    false },
	{ "vkGetDataGraphPipelinePropertiesARM", DEVICE, offsetof(struct device_calls,
	    GetDataGraphPipelinePropertiesARM),
	    (PFN_vkVoidFunction)vkGetDataGraphPipelinePropertiesARM, 499, false
	    },
	{ "vkGetDataGraphPipelineSessionBindPointRequirementsARM", DEVICE,
	    offsetof(struct device_calls,
	    GetDataGraphPipelineSessionBindPointRequirementsARM),
	    (PFN_vkVoidFunction)vkGetDataGraphPipelineSessionBindPointRequirementsARM,
	    500, false },
	{ "vkGetDataGraphPipelineSessionMemoryRequirementsARM", DEVICE,
	    offsetof(struct device_calls,
	    GetDataGraphPipelineSessionMemoryRequirementsARM),
	    (PFN_vkVoidFunction)vkGetDataGraphPipelineSessionMemoryRequirementsARM,
	    501, false },
	{ "vkGetDeferredOperationMaxConcurrencyKHR", DEVICE, offsetof(struct
	    device_calls, GetDeferredOperationMaxConcurrencyKHR),
	    (PFN_vkVoidFunction)vkGetDeferredOperationMaxConcurrencyKHR, 502, false
	    },
	{ "vkGetDeferredOperationResultKHR", DEVICE, offsetof(struct device_calls,
	    GetDeferredOperationResultKHR),
	    (PFN_vkVoidFunction)vkGetDeferredOperationResultKHR, 503, false },
	{ "vkGetDescriptorEXT", DEVICE, offsetof(struct device_calls,
	    GetDescriptorEXT), (PFN_vkVoidFunction)vkGetDescriptorEXT, 504, false
	    },
	{ "vkGetDescriptorSetHostMappingVALVE", DEVICE, offsetof(struct device_calls,
	    GetDescriptorSetHostMappingVALVE),
	    (PFN_vkVoidFunction)vkGetDescriptorSetHostMappingVALVE, 505, false
	    },
	{ "vkGetDescriptorSetLayoutBindingOffsetEXT", DEVICE, offsetof(struct
	    device_calls, GetDescriptorSetLayoutBindingOffsetEXT),
	    (PFN_vkVoidFunction)vkGetDescriptorSetLayoutBindingOffsetEXT, 506, false
	    },
	{ "vkGetDescriptorSetLayoutHostMappingInfoVALVE", DEVICE, offsetof(struct
	    device_calls, GetDescriptorSetLayoutHostMappingInfoVALVE),
	    (PFN_vkVoidFunction)vkGetDescriptorSetLayoutHostMappingInfoVALVE, 507,
	    false },
	{ "vkGetDescriptorSetLayoutSizeEXT", DEVICE, offsetof(struct device_calls,
	    GetDescriptorSetLayoutSizeEXT),
	    (PFN_vkVoidFunction)vkGetDescriptorSetLayoutSizeEXT, 508, false },
	{ "vkGetDescriptorSetLayoutSupport", DEVICE, offsetof(struct device_calls,
	    GetDescriptorSetLayoutSupport),
	    (PFN_vkVoidFunction)vkGetDescriptorSetLayoutSupport, 510, false },
	{ "vkGetDescriptorSetLayoutSupportKHR", DEVICE, offsetof(struct device_calls,
	    GetDescriptorSetLayoutSupportKHR),
	    (PFN_vkVoidFunction)vkGetDescriptorSetLayoutSupportKHR, 509, false
	    },
	{ "vkGetDeviceAccelerationStructureCompatibilityKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceAccelerationStructureCompatibilityKHR),
	    (PFN_vkVoidFunction)vkGetDeviceAccelerationStructureCompatibilityKHR, 511,
	    false },
	{ "vkGetDeviceBufferMemoryRequirements", DEVICE, offsetof(struct device_calls,
	    GetDeviceBufferMemoryRequirements),
	    (PFN_vkVoidFunction)vkGetDeviceBufferMemoryRequirements, 513, false
	    },
	{ "vkGetDeviceBufferMemoryRequirementsKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceBufferMemoryRequirementsKHR),
	    (PFN_vkVoidFunction)vkGetDeviceBufferMemoryRequirementsKHR, 512, false
	    },
	{ "vkGetDeviceCombinedImageSamplerIndexNVX", DEVICE, offsetof(struct
	    device_calls, GetDeviceCombinedImageSamplerIndexNVX),
	    (PFN_vkVoidFunction)vkGetDeviceCombinedImageSamplerIndexNVX, 514, false
	    },
	{ "vkGetDeviceFaultDebugInfoKHR", DEVICE, offsetof(struct device_calls,
	    GetDeviceFaultDebugInfoKHR),
	    (PFN_vkVoidFunction)vkGetDeviceFaultDebugInfoKHR, 515, false },
	{ "vkGetDeviceFaultInfoEXT", DEVICE, offsetof(struct device_calls,
	    GetDeviceFaultInfoEXT), (PFN_vkVoidFunction)vkGetDeviceFaultInfoEXT, 516,
	    false },
	{ "vkGetDeviceFaultReportsKHR", DEVICE, offsetof(struct device_calls,
	    GetDeviceFaultReportsKHR), (PFN_vkVoidFunction)vkGetDeviceFaultReportsKHR,
	    517, false },
	{ "vkGetDeviceGroupPeerMemoryFeatures", DEVICE, offsetof(struct device_calls,
	    GetDeviceGroupPeerMemoryFeatures),
	    (PFN_vkVoidFunction)vkGetDeviceGroupPeerMemoryFeatures, 519, false
	    },
	{ "vkGetDeviceGroupPeerMemoryFeaturesKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceGroupPeerMemoryFeaturesKHR),
	    (PFN_vkVoidFunction)vkGetDeviceGroupPeerMemoryFeaturesKHR, 518, false
	    },
	{ "vkGetDeviceGroupPresentCapabilitiesKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceGroupPresentCapabilitiesKHR),
	    (PFN_vkVoidFunction)vkGetDeviceGroupPresentCapabilitiesKHR, 520, false
	    },
	{ "vkGetDeviceGroupSurfacePresentModesKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceGroupSurfacePresentModesKHR),
	    (PFN_vkVoidFunction)vkGetDeviceGroupSurfacePresentModesKHR, 521, true
	    },
	{ "vkGetDeviceImageMemoryRequirements", DEVICE, offsetof(struct device_calls,
	    GetDeviceImageMemoryRequirements),
	    (PFN_vkVoidFunction)vkGetDeviceImageMemoryRequirements, 523, false
	    },
	{ "vkGetDeviceImageMemoryRequirementsKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceImageMemoryRequirementsKHR),
	    (PFN_vkVoidFunction)vkGetDeviceImageMemoryRequirementsKHR, 522, false
	    },
	{ "vkGetDeviceImageSparseMemoryRequirements", DEVICE, offsetof(struct
	    device_calls, GetDeviceImageSparseMemoryRequirements),
	    (PFN_vkVoidFunction)vkGetDeviceImageSparseMemoryRequirements, 525, false
	    },
	{ "vkGetDeviceImageSparseMemoryRequirementsKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceImageSparseMemoryRequirementsKHR),
	    (PFN_vkVoidFunction)vkGetDeviceImageSparseMemoryRequirementsKHR, 524,
	    false },
	{ "vkGetDeviceImageSubresourceLayout", DEVICE, offsetof(struct device_calls,
	    GetDeviceImageSubresourceLayout),
	    (PFN_vkVoidFunction)vkGetDeviceImageSubresourceLayout, 527, false },
	{ "vkGetDeviceImageSubresourceLayoutKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceImageSubresourceLayoutKHR),
	    (PFN_vkVoidFunction)vkGetDeviceImageSubresourceLayoutKHR, 526, false
	    },
	{ "vkGetDeviceInternalHandleNV", DEVICE, offsetof(struct device_calls,
	    GetDeviceInternalHandleNV),
	    (PFN_vkVoidFunction)vkGetDeviceInternalHandleNV, 528, false },
	{ "vkGetDeviceMemoryCommitment", DEVICE, offsetof(struct device_calls,
	    GetDeviceMemoryCommitment),
	    (PFN_vkVoidFunction)vkGetDeviceMemoryCommitment, 529, false },
	{ "vkGetDeviceMemoryOpaqueCaptureAddress", DEVICE, offsetof(struct
	    device_calls, GetDeviceMemoryOpaqueCaptureAddress),
	    (PFN_vkVoidFunction)vkGetDeviceMemoryOpaqueCaptureAddress, 531, false
	    },
	{ "vkGetDeviceMemoryOpaqueCaptureAddressKHR", DEVICE, offsetof(struct
	    device_calls, GetDeviceMemoryOpaqueCaptureAddressKHR),
	    (PFN_vkVoidFunction)vkGetDeviceMemoryOpaqueCaptureAddressKHR, 530, false
	    },
	{ "vkGetDeviceMicromapCompatibilityEXT", DEVICE, offsetof(struct device_calls,
	    GetDeviceMicromapCompatibilityEXT),
	    (PFN_vkVoidFunction)vkGetDeviceMicromapCompatibilityEXT, 532, false
	    },
	{ "vkGetDeviceProcAddr", DEVICE, offsetof(struct device_calls,
	    GetDeviceProcAddr), (PFN_vkVoidFunction)vkGetDeviceProcAddr, 533, true
	    },
	{ "vkGetDeviceQueue", DEVICE, offsetof(struct device_calls, GetDeviceQueue),
	    (PFN_vkVoidFunction)vkGetDeviceQueue, 534, true },
	{ "vkGetDeviceQueue2", DEVICE, offsetof(struct device_calls, GetDeviceQueue2),
	    (PFN_vkVoidFunction)vkGetDeviceQueue2, 535, true },
	{ "vkGetDeviceSubpassShadingMaxWorkgroupSizeHUAWEI", DEVICE, offsetof(struct
	    device_calls, GetDeviceSubpassShadingMaxWorkgroupSizeHUAWEI),
	    (PFN_vkVoidFunction)vkGetDeviceSubpassShadingMaxWorkgroupSizeHUAWEI, 536,
	    false },
	{ "vkGetDeviceTensorMemoryRequirementsARM", DEVICE, offsetof(struct
	    device_calls, GetDeviceTensorMemoryRequirementsARM),
	    (PFN_vkVoidFunction)vkGetDeviceTensorMemoryRequirementsARM, 537, false
	    },
	{ "vkGetDisplayModeProperties2KHR", PHYSICAL, offsetof(struct driver_calls,
	    GetDisplayModeProperties2KHR),
	    (PFN_vkVoidFunction)vkGetDisplayModeProperties2KHR, 538, false },
	{ "vkGetDisplayModePropertiesKHR", PHYSICAL, offsetof(struct driver_calls,
	    GetDisplayModePropertiesKHR),
	    (PFN_vkVoidFunction)vkGetDisplayModePropertiesKHR, 539, false },
	{ "vkGetDisplayPlaneCapabilities2KHR", PHYSICAL, offsetof(struct driver_calls,
	    GetDisplayPlaneCapabilities2KHR),
	    (PFN_vkVoidFunction)vkGetDisplayPlaneCapabilities2KHR, 540, false },
	{ "vkGetDisplayPlaneCapabilitiesKHR", PHYSICAL, offsetof(struct driver_calls,
	    GetDisplayPlaneCapabilitiesKHR),
	    (PFN_vkVoidFunction)vkGetDisplayPlaneCapabilitiesKHR, 541, false },
	{ "vkGetDisplayPlaneSupportedDisplaysKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetDisplayPlaneSupportedDisplaysKHR),
	    (PFN_vkVoidFunction)vkGetDisplayPlaneSupportedDisplaysKHR, 542, false
	    },
	{ "vkGetDrmDisplayEXT", PHYSICAL, offsetof(struct driver_calls,
	    GetDrmDisplayEXT), (PFN_vkVoidFunction)vkGetDrmDisplayEXT, 543, false
	    },
	{ "vkGetDynamicRenderingTilePropertiesQCOM", DEVICE, offsetof(struct
	    device_calls, GetDynamicRenderingTilePropertiesQCOM),
	    (PFN_vkVoidFunction)vkGetDynamicRenderingTilePropertiesQCOM, 544, false
	    },
	{ "vkGetEventStatus", DEVICE, offsetof(struct device_calls, GetEventStatus),
	    (PFN_vkVoidFunction)vkGetEventStatus, 545, false },
	{ "vkGetExternalComputeQueueDataNV", DEVICE, offsetof(struct device_calls,
	    GetExternalComputeQueueDataNV),
	    (PFN_vkVoidFunction)vkGetExternalComputeQueueDataNV, 546, false },
	{ "vkGetFenceFdKHR", DEVICE, offsetof(struct device_calls, GetFenceFdKHR),
	    (PFN_vkVoidFunction)vkGetFenceFdKHR, 547, false },
	{ "vkGetFenceStatus", DEVICE, offsetof(struct device_calls, GetFenceStatus),
	    (PFN_vkVoidFunction)vkGetFenceStatus, 548, false },
	{ "vkGetFramebufferTilePropertiesQCOM", DEVICE, offsetof(struct device_calls,
	    GetFramebufferTilePropertiesQCOM),
	    (PFN_vkVoidFunction)vkGetFramebufferTilePropertiesQCOM, 549, false
	    },
	{ "vkGetGeneratedCommandsMemoryRequirementsEXT", DEVICE, offsetof(struct
	    device_calls, GetGeneratedCommandsMemoryRequirementsEXT),
	    (PFN_vkVoidFunction)vkGetGeneratedCommandsMemoryRequirementsEXT, 550,
	    false },
	{ "vkGetGeneratedCommandsMemoryRequirementsNV", DEVICE, offsetof(struct
	    device_calls, GetGeneratedCommandsMemoryRequirementsNV),
	    (PFN_vkVoidFunction)vkGetGeneratedCommandsMemoryRequirementsNV, 551, false
	    },
	{ "vkGetGpaDeviceClockInfoAMD", DEVICE, offsetof(struct device_calls,
	    GetGpaDeviceClockInfoAMD), (PFN_vkVoidFunction)vkGetGpaDeviceClockInfoAMD,
	    552, false },
	{ "vkGetGpaSessionResultsAMD", DEVICE, offsetof(struct device_calls,
	    GetGpaSessionResultsAMD), (PFN_vkVoidFunction)vkGetGpaSessionResultsAMD,
	    553, false },
	{ "vkGetGpaSessionStatusAMD", DEVICE, offsetof(struct device_calls,
	    GetGpaSessionStatusAMD), (PFN_vkVoidFunction)vkGetGpaSessionStatusAMD,
	    554, false },
	{ "vkGetImageDrmFormatModifierPropertiesEXT", DEVICE, offsetof(struct
	    device_calls, GetImageDrmFormatModifierPropertiesEXT),
	    (PFN_vkVoidFunction)vkGetImageDrmFormatModifierPropertiesEXT, 555, false
	    },
	{ "vkGetImageMemoryRequirements", DEVICE, offsetof(struct device_calls,
	    GetImageMemoryRequirements),
	    (PFN_vkVoidFunction)vkGetImageMemoryRequirements, 556, false },
	{ "vkGetImageMemoryRequirements2", DEVICE, offsetof(struct device_calls,
	    GetImageMemoryRequirements2),
	    (PFN_vkVoidFunction)vkGetImageMemoryRequirements2, 558, false },
	{ "vkGetImageMemoryRequirements2KHR", DEVICE, offsetof(struct device_calls,
	    GetImageMemoryRequirements2KHR),
	    (PFN_vkVoidFunction)vkGetImageMemoryRequirements2KHR, 557, false },
	{ "vkGetImageOpaqueCaptureDataEXT", DEVICE, offsetof(struct device_calls,
	    GetImageOpaqueCaptureDataEXT),
	    (PFN_vkVoidFunction)vkGetImageOpaqueCaptureDataEXT, 559, false },
	{ "vkGetImageOpaqueCaptureDescriptorDataEXT", DEVICE, offsetof(struct
	    device_calls, GetImageOpaqueCaptureDescriptorDataEXT),
	    (PFN_vkVoidFunction)vkGetImageOpaqueCaptureDescriptorDataEXT, 560, false
	    },
	{ "vkGetImageSparseMemoryRequirements", DEVICE, offsetof(struct device_calls,
	    GetImageSparseMemoryRequirements),
	    (PFN_vkVoidFunction)vkGetImageSparseMemoryRequirements, 561, false
	    },
	{ "vkGetImageSparseMemoryRequirements2", DEVICE, offsetof(struct device_calls,
	    GetImageSparseMemoryRequirements2),
	    (PFN_vkVoidFunction)vkGetImageSparseMemoryRequirements2, 563, false
	    },
	{ "vkGetImageSparseMemoryRequirements2KHR", DEVICE, offsetof(struct
	    device_calls, GetImageSparseMemoryRequirements2KHR),
	    (PFN_vkVoidFunction)vkGetImageSparseMemoryRequirements2KHR, 562, false
	    },
	{ "vkGetImageSubresourceLayout", DEVICE, offsetof(struct device_calls,
	    GetImageSubresourceLayout),
	    (PFN_vkVoidFunction)vkGetImageSubresourceLayout, 564, false },
	{ "vkGetImageSubresourceLayout2", DEVICE, offsetof(struct device_calls,
	    GetImageSubresourceLayout2),
	    (PFN_vkVoidFunction)vkGetImageSubresourceLayout2, 566, false },
	{ "vkGetImageSubresourceLayout2EXT", DEVICE, offsetof(struct device_calls,
	    GetImageSubresourceLayout2EXT),
	    (PFN_vkVoidFunction)vkGetImageSubresourceLayout2EXT, 567, false },
	{ "vkGetImageSubresourceLayout2KHR", DEVICE, offsetof(struct device_calls,
	    GetImageSubresourceLayout2KHR),
	    (PFN_vkVoidFunction)vkGetImageSubresourceLayout2KHR, 565, false },
	{ "vkGetImageViewAddressNVX", DEVICE, offsetof(struct device_calls,
	    GetImageViewAddressNVX), (PFN_vkVoidFunction)vkGetImageViewAddressNVX,
	    568, false },
	{ "vkGetImageViewHandle64NVX", DEVICE, offsetof(struct device_calls,
	    GetImageViewHandle64NVX), (PFN_vkVoidFunction)vkGetImageViewHandle64NVX,
	    569, false },
	{ "vkGetImageViewHandleNVX", DEVICE, offsetof(struct device_calls,
	    GetImageViewHandleNVX), (PFN_vkVoidFunction)vkGetImageViewHandleNVX, 570,
	    false },
	{ "vkGetImageViewOpaqueCaptureDescriptorDataEXT", DEVICE, offsetof(struct
	    device_calls, GetImageViewOpaqueCaptureDescriptorDataEXT),
	    (PFN_vkVoidFunction)vkGetImageViewOpaqueCaptureDescriptorDataEXT, 571,
	    false },
	{ "vkGetInstanceProcAddr", GLOBAL, 0,
	    (PFN_vkVoidFunction)vkGetInstanceProcAddr, 572, true },
	{ "vkGetLatencyTimingsLegacyNV", DEVICE, offsetof(struct device_calls,
	    GetLatencyTimingsLegacyNV),
	    (PFN_vkVoidFunction)vkGetLatencyTimingsLegacyNV, 573, false },
	{ "vkGetLatencyTimingsNV", DEVICE, offsetof(struct device_calls,
	    GetLatencyTimingsNV), (PFN_vkVoidFunction)vkGetLatencyTimingsNV, 574,
	    false },
	{ "vkGetMemoryFdKHR", DEVICE, offsetof(struct device_calls, GetMemoryFdKHR),
	    (PFN_vkVoidFunction)vkGetMemoryFdKHR, 575, false },
	{ "vkGetMemoryFdPropertiesKHR", DEVICE, offsetof(struct device_calls,
	    GetMemoryFdPropertiesKHR), (PFN_vkVoidFunction)vkGetMemoryFdPropertiesKHR,
	    576, false },
	{ "vkGetMemoryHostPointerPropertiesEXT", DEVICE, offsetof(struct device_calls,
	    GetMemoryHostPointerPropertiesEXT),
	    (PFN_vkVoidFunction)vkGetMemoryHostPointerPropertiesEXT, 577, false
	    },
	{ "vkGetMemoryRemoteAddressNV", DEVICE, offsetof(struct device_calls,
	    GetMemoryRemoteAddressNV), (PFN_vkVoidFunction)vkGetMemoryRemoteAddressNV,
	    578, false },
	{ "vkGetMicromapBuildSizesEXT", DEVICE, offsetof(struct device_calls,
	    GetMicromapBuildSizesEXT), (PFN_vkVoidFunction)vkGetMicromapBuildSizesEXT,
	    579, false },
	{ "vkGetPartitionedAccelerationStructuresBuildSizesNV", DEVICE,
	    offsetof(struct device_calls,
	    GetPartitionedAccelerationStructuresBuildSizesNV),
	    (PFN_vkVoidFunction)vkGetPartitionedAccelerationStructuresBuildSizesNV,
	    580, false },
	{ "vkGetPastPresentationTimingEXT", DEVICE, offsetof(struct device_calls,
	    GetPastPresentationTimingEXT),
	    (PFN_vkVoidFunction)vkGetPastPresentationTimingEXT, 581, false },
	{ "vkGetPastPresentationTimingGOOGLE", DEVICE, offsetof(struct device_calls,
	    GetPastPresentationTimingGOOGLE),
	    (PFN_vkVoidFunction)vkGetPastPresentationTimingGOOGLE, 582, false },
	{ "vkGetPerformanceParameterINTEL", DEVICE, offsetof(struct device_calls,
	    GetPerformanceParameterINTEL),
	    (PFN_vkVoidFunction)vkGetPerformanceParameterINTEL, 583, false },
	{ "vkGetPhysicalDeviceCalibrateableTimeDomainsEXT", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceCalibrateableTimeDomainsEXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCalibrateableTimeDomainsEXT, 585,
	    false },
	{ "vkGetPhysicalDeviceCalibrateableTimeDomainsKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceCalibrateableTimeDomainsKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCalibrateableTimeDomainsKHR, 584,
	    false },
	{ "vkGetPhysicalDeviceCooperativeMatrixFlexibleDimensionsPropertiesNV",
	    PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceCooperativeMatrixFlexibleDimensionsPropertiesNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCooperativeMatrixFlexibleDimensionsPropertiesNV, 586, false },
	{ "vkGetPhysicalDeviceCooperativeMatrixProperties2EXT", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceCooperativeMatrixProperties2EXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCooperativeMatrixProperties2EXT,
	    587, false },
	{ "vkGetPhysicalDeviceCooperativeMatrixPropertiesKHR", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceCooperativeMatrixPropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCooperativeMatrixPropertiesKHR,
	    588, false },
	{ "vkGetPhysicalDeviceCooperativeMatrixPropertiesNV", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceCooperativeMatrixPropertiesNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCooperativeMatrixPropertiesNV, 589,
	    false },
	{ "vkGetPhysicalDeviceCooperativeVectorPropertiesEXT", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceCooperativeVectorPropertiesEXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCooperativeVectorPropertiesEXT,
	    591, false },
	{ "vkGetPhysicalDeviceCooperativeVectorPropertiesNV", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceCooperativeVectorPropertiesNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceCooperativeVectorPropertiesNV, 590,
	    false },
	{ "vkGetPhysicalDeviceDescriptorSizeEXT", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceDescriptorSizeEXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceDescriptorSizeEXT, 592, false
	    },
	{ "vkGetPhysicalDeviceDisplayPlaneProperties2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceDisplayPlaneProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceDisplayPlaneProperties2KHR, 593,
	    false },
	{ "vkGetPhysicalDeviceDisplayPlanePropertiesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceDisplayPlanePropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceDisplayPlanePropertiesKHR, 594,
	    false },
	{ "vkGetPhysicalDeviceDisplayProperties2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceDisplayProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceDisplayProperties2KHR, 595, false
	    },
	{ "vkGetPhysicalDeviceDisplayPropertiesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceDisplayPropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceDisplayPropertiesKHR, 596, false
	    },
	{ "vkGetPhysicalDeviceExternalBufferProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceExternalBufferProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalBufferProperties, 598,
	    false },
	{ "vkGetPhysicalDeviceExternalBufferPropertiesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceExternalBufferPropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalBufferPropertiesKHR, 597,
	    false },
	{ "vkGetPhysicalDeviceExternalFenceProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceExternalFenceProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalFenceProperties, 600, false
	    },
	{ "vkGetPhysicalDeviceExternalFencePropertiesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceExternalFencePropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalFencePropertiesKHR, 599,
	    false },
	{ "vkGetPhysicalDeviceExternalImageFormatPropertiesNV", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceExternalImageFormatPropertiesNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalImageFormatPropertiesNV,
	    601, false },
	{ "vkGetPhysicalDeviceExternalSemaphoreProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceExternalSemaphoreProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalSemaphoreProperties, 603,
	    false },
	{ "vkGetPhysicalDeviceExternalSemaphorePropertiesKHR", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceExternalSemaphorePropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalSemaphorePropertiesKHR,
	    602, false },
	{ "vkGetPhysicalDeviceExternalTensorPropertiesARM", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceExternalTensorPropertiesARM),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceExternalTensorPropertiesARM, 604,
	    false },
	{ "vkGetPhysicalDeviceFeatures", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceFeatures),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFeatures, 605, false },
	{ "vkGetPhysicalDeviceFeatures2", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceFeatures2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFeatures2, 607, false },
	{ "vkGetPhysicalDeviceFeatures2KHR", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceFeatures2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFeatures2KHR, 606, false },
	{ "vkGetPhysicalDeviceFormatProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceFormatProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFormatProperties, 608, false
	    },
	{ "vkGetPhysicalDeviceFormatProperties2", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceFormatProperties2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFormatProperties2, 610, false
	    },
	{ "vkGetPhysicalDeviceFormatProperties2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceFormatProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFormatProperties2KHR, 609, false
	    },
	{ "vkGetPhysicalDeviceFragmentShadingRatesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceFragmentShadingRatesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceFragmentShadingRatesKHR, 611, false
	    },
	{ "vkGetPhysicalDeviceImageFormatProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceImageFormatProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceImageFormatProperties, 612, false
	    },
	{ "vkGetPhysicalDeviceImageFormatProperties2", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceImageFormatProperties2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceImageFormatProperties2, 614, false
	    },
	{ "vkGetPhysicalDeviceImageFormatProperties2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceImageFormatProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceImageFormatProperties2KHR, 613,
	    false },
	{ "vkGetPhysicalDeviceInternalHandleNV", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceInternalHandleNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceInternalHandleNV, 615, false
	    },
	{ "vkGetPhysicalDeviceMemoryProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceMemoryProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceMemoryProperties, 616, false
	    },
	{ "vkGetPhysicalDeviceMemoryProperties2", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceMemoryProperties2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceMemoryProperties2, 618, false
	    },
	{ "vkGetPhysicalDeviceMemoryProperties2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceMemoryProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceMemoryProperties2KHR, 617, false
	    },
	{ "vkGetPhysicalDeviceMultisamplePropertiesEXT", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceMultisamplePropertiesEXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceMultisamplePropertiesEXT, 619,
	    false },
	{ "vkGetPhysicalDeviceOpticalFlowImageFormatsNV", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceOpticalFlowImageFormatsNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceOpticalFlowImageFormatsNV, 620,
	    false },
	{ "vkGetPhysicalDevicePresentRectanglesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDevicePresentRectanglesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDevicePresentRectanglesKHR, 621, true
	    },
	{ "vkGetPhysicalDeviceProperties", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceProperties, 622, false },
	{ "vkGetPhysicalDeviceProperties2", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceProperties2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceProperties2, 624, false },
	{ "vkGetPhysicalDeviceProperties2KHR", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceProperties2KHR, 623, false },
	{ "vkGetPhysicalDeviceQueueFamilyDataGraphEngineOperationPropertiesARM",
	    PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceQueueFamilyDataGraphEngineOperationPropertiesARM),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyDataGraphEngineOperationPropertiesARM, 625, false },
	{ "vkGetPhysicalDeviceQueueFamilyDataGraphOpticalFlowImageFormatsARM",
	    PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceQueueFamilyDataGraphOpticalFlowImageFormatsARM),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyDataGraphOpticalFlowImageFormatsARM, 626, false },
	{ "vkGetPhysicalDeviceQueueFamilyDataGraphProcessingEnginePropertiesARM",
	    PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceQueueFamilyDataGraphProcessingEnginePropertiesARM),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyDataGraphProcessingEnginePropertiesARM, 627, false },
	{ "vkGetPhysicalDeviceQueueFamilyDataGraphPropertiesARM", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceQueueFamilyDataGraphPropertiesARM),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyDataGraphPropertiesARM,
	    628, false },
	{ "vkGetPhysicalDeviceQueueFamilyPerformanceQueryPassesKHR", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceQueueFamilyPerformanceQueryPassesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyPerformanceQueryPassesKHR, 629, false },
	{ "vkGetPhysicalDeviceQueueFamilyProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceQueueFamilyProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyProperties, 630, false
	    },
	{ "vkGetPhysicalDeviceQueueFamilyProperties2", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceQueueFamilyProperties2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyProperties2, 632, false
	    },
	{ "vkGetPhysicalDeviceQueueFamilyProperties2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceQueueFamilyProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceQueueFamilyProperties2KHR, 631,
	    false },
	{ "vkGetPhysicalDeviceSparseImageFormatProperties", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSparseImageFormatProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSparseImageFormatProperties, 633,
	    false },
	{ "vkGetPhysicalDeviceSparseImageFormatProperties2", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSparseImageFormatProperties2),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSparseImageFormatProperties2, 635,
	    false },
	{ "vkGetPhysicalDeviceSparseImageFormatProperties2KHR", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceSparseImageFormatProperties2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSparseImageFormatProperties2KHR,
	    634, false },
	{ "vkGetPhysicalDeviceSupportedFramebufferMixedSamplesCombinationsNV",
	    PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceSupportedFramebufferMixedSamplesCombinationsNV),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSupportedFramebufferMixedSamplesCombinationsNV, 636, false },
	{ "vkGetPhysicalDeviceSurfaceCapabilities2EXT", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfaceCapabilities2EXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfaceCapabilities2EXT, 637, true
	    },
	{ "vkGetPhysicalDeviceSurfaceCapabilities2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfaceCapabilities2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfaceCapabilities2KHR, 638, true
	    },
	{ "vkGetPhysicalDeviceSurfaceCapabilitiesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfaceCapabilitiesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfaceCapabilitiesKHR, 639, true
	    },
	{ "vkGetPhysicalDeviceSurfaceFormats2KHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfaceFormats2KHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfaceFormats2KHR, 640, true
	    },
	{ "vkGetPhysicalDeviceSurfaceFormatsKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfaceFormatsKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfaceFormatsKHR, 641, true
	    },
	{ "vkGetPhysicalDeviceSurfacePresentModesKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfacePresentModesKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfacePresentModesKHR, 642, true
	    },
	{ "vkGetPhysicalDeviceSurfaceSupportKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceSurfaceSupportKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceSurfaceSupportKHR, 643, true
	    },
	{ "vkGetPhysicalDeviceToolProperties", PHYSICAL, offsetof(struct driver_calls,
	    GetPhysicalDeviceToolProperties),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceToolProperties, 645, true },
	{ "vkGetPhysicalDeviceToolPropertiesEXT", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceToolPropertiesEXT),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceToolPropertiesEXT, 644, true
	    },
	{ "vkGetPhysicalDeviceWaylandPresentationSupportKHR", PHYSICAL,
	    offsetof(struct driver_calls,
	    GetPhysicalDeviceWaylandPresentationSupportKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceWaylandPresentationSupportKHR, 646,
	    false },
	{ "vkGetPhysicalDeviceXcbPresentationSupportKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceXcbPresentationSupportKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceXcbPresentationSupportKHR, 647,
	    false },
	{ "vkGetPhysicalDeviceXlibPresentationSupportKHR", PHYSICAL, offsetof(struct
	    driver_calls, GetPhysicalDeviceXlibPresentationSupportKHR),
	    (PFN_vkVoidFunction)vkGetPhysicalDeviceXlibPresentationSupportKHR, 648,
	    false },
	{ "vkGetPipelineBinaryDataKHR", DEVICE, offsetof(struct device_calls,
	    GetPipelineBinaryDataKHR), (PFN_vkVoidFunction)vkGetPipelineBinaryDataKHR,
	    649, false },
	{ "vkGetPipelineCacheData", DEVICE, offsetof(struct device_calls,
	    GetPipelineCacheData), (PFN_vkVoidFunction)vkGetPipelineCacheData, 650,
	    false },
	{ "vkGetPipelineExecutableInternalRepresentationsKHR", DEVICE, offsetof(struct
	    device_calls, GetPipelineExecutableInternalRepresentationsKHR),
	    (PFN_vkVoidFunction)vkGetPipelineExecutableInternalRepresentationsKHR,
	    651, false },
	{ "vkGetPipelineExecutablePropertiesKHR", DEVICE, offsetof(struct
	    device_calls, GetPipelineExecutablePropertiesKHR),
	    (PFN_vkVoidFunction)vkGetPipelineExecutablePropertiesKHR, 652, false
	    },
	{ "vkGetPipelineExecutableStatisticsKHR", DEVICE, offsetof(struct
	    device_calls, GetPipelineExecutableStatisticsKHR),
	    (PFN_vkVoidFunction)vkGetPipelineExecutableStatisticsKHR, 653, false
	    },
	{ "vkGetPipelineIndirectDeviceAddressNV", DEVICE, offsetof(struct
	    device_calls, GetPipelineIndirectDeviceAddressNV),
	    (PFN_vkVoidFunction)vkGetPipelineIndirectDeviceAddressNV, 654, false
	    },
	{ "vkGetPipelineIndirectMemoryRequirementsNV", DEVICE, offsetof(struct
	    device_calls, GetPipelineIndirectMemoryRequirementsNV),
	    (PFN_vkVoidFunction)vkGetPipelineIndirectMemoryRequirementsNV, 655, false
	    },
	{ "vkGetPipelineKeyKHR", DEVICE, offsetof(struct device_calls,
	    GetPipelineKeyKHR), (PFN_vkVoidFunction)vkGetPipelineKeyKHR, 656, false
	    },
	{ "vkGetPipelinePropertiesEXT", DEVICE, offsetof(struct device_calls,
	    GetPipelinePropertiesEXT), (PFN_vkVoidFunction)vkGetPipelinePropertiesEXT,
	    657, false },
	{ "vkGetPrivateData", DEVICE, offsetof(struct device_calls, GetPrivateData),
	    (PFN_vkVoidFunction)vkGetPrivateData, 659, false },
	{ "vkGetPrivateDataEXT", DEVICE, offsetof(struct device_calls,
	    GetPrivateDataEXT), (PFN_vkVoidFunction)vkGetPrivateDataEXT, 658, false
	    },
	{ "vkGetQueryPoolResults", DEVICE, offsetof(struct device_calls,
	    GetQueryPoolResults), (PFN_vkVoidFunction)vkGetQueryPoolResults, 660,
	    false },
	{ "vkGetQueueCheckpointData2NV", DEVICE, offsetof(struct device_calls,
	    GetQueueCheckpointData2NV),
	    (PFN_vkVoidFunction)vkGetQueueCheckpointData2NV, 661, false },
	{ "vkGetQueueCheckpointDataNV", DEVICE, offsetof(struct device_calls,
	    GetQueueCheckpointDataNV), (PFN_vkVoidFunction)vkGetQueueCheckpointDataNV,
	    662, false },
	{ "vkGetQueueInternalHandleNV", DEVICE, offsetof(struct device_calls,
	    GetQueueInternalHandleNV), (PFN_vkVoidFunction)vkGetQueueInternalHandleNV,
	    663, false },
	{ "vkGetRandROutputDisplayEXT", PHYSICAL, offsetof(struct driver_calls,
	    GetRandROutputDisplayEXT), (PFN_vkVoidFunction)vkGetRandROutputDisplayEXT,
	    664, false },
	{ "vkGetRayTracingCaptureReplayShaderGroupHandlesKHR", DEVICE, offsetof(struct
	    device_calls, GetRayTracingCaptureReplayShaderGroupHandlesKHR),
	    (PFN_vkVoidFunction)vkGetRayTracingCaptureReplayShaderGroupHandlesKHR,
	    665, false },
	{ "vkGetRayTracingShaderGroupHandlesKHR", DEVICE, offsetof(struct
	    device_calls, GetRayTracingShaderGroupHandlesKHR),
	    (PFN_vkVoidFunction)vkGetRayTracingShaderGroupHandlesKHR, 667, false
	    },
	{ "vkGetRayTracingShaderGroupHandlesNV", DEVICE, offsetof(struct device_calls,
	    GetRayTracingShaderGroupHandlesNV),
	    (PFN_vkVoidFunction)vkGetRayTracingShaderGroupHandlesNV, 666, false
	    },
	{ "vkGetRayTracingShaderGroupStackSizeKHR", DEVICE, offsetof(struct
	    device_calls, GetRayTracingShaderGroupStackSizeKHR),
	    (PFN_vkVoidFunction)vkGetRayTracingShaderGroupStackSizeKHR, 668, false
	    },
	{ "vkGetRefreshCycleDurationGOOGLE", DEVICE, offsetof(struct device_calls,
	    GetRefreshCycleDurationGOOGLE),
	    (PFN_vkVoidFunction)vkGetRefreshCycleDurationGOOGLE, 669, false },
	{ "vkGetRenderAreaGranularity", DEVICE, offsetof(struct device_calls,
	    GetRenderAreaGranularity), (PFN_vkVoidFunction)vkGetRenderAreaGranularity,
	    670, false },
	{ "vkGetRenderingAreaGranularity", DEVICE, offsetof(struct device_calls,
	    GetRenderingAreaGranularity),
	    (PFN_vkVoidFunction)vkGetRenderingAreaGranularity, 672, false },
	{ "vkGetRenderingAreaGranularityKHR", DEVICE, offsetof(struct device_calls,
	    GetRenderingAreaGranularityKHR),
	    (PFN_vkVoidFunction)vkGetRenderingAreaGranularityKHR, 671, false },
	{ "vkGetSamplerOpaqueCaptureDescriptorDataEXT", DEVICE, offsetof(struct
	    device_calls, GetSamplerOpaqueCaptureDescriptorDataEXT),
	    (PFN_vkVoidFunction)vkGetSamplerOpaqueCaptureDescriptorDataEXT, 673, false
	    },
	{ "vkGetSemaphoreCounterValue", DEVICE, offsetof(struct device_calls,
	    GetSemaphoreCounterValue), (PFN_vkVoidFunction)vkGetSemaphoreCounterValue,
	    675, false },
	{ "vkGetSemaphoreCounterValueKHR", DEVICE, offsetof(struct device_calls,
	    GetSemaphoreCounterValueKHR),
	    (PFN_vkVoidFunction)vkGetSemaphoreCounterValueKHR, 674, false },
	{ "vkGetSemaphoreFdKHR", DEVICE, offsetof(struct device_calls,
	    GetSemaphoreFdKHR), (PFN_vkVoidFunction)vkGetSemaphoreFdKHR, 676, false
	    },
	{ "vkGetShaderBinaryDataEXT", DEVICE, offsetof(struct device_calls,
	    GetShaderBinaryDataEXT), (PFN_vkVoidFunction)vkGetShaderBinaryDataEXT,
	    677, false },
	{ "vkGetShaderInfoAMD", DEVICE, offsetof(struct device_calls,
	    GetShaderInfoAMD), (PFN_vkVoidFunction)vkGetShaderInfoAMD, 678, false
	    },
	{ "vkGetShaderInstrumentationValuesARM", DEVICE, offsetof(struct device_calls,
	    GetShaderInstrumentationValuesARM),
	    (PFN_vkVoidFunction)vkGetShaderInstrumentationValuesARM, 679, false
	    },
	{ "vkGetShaderModuleCreateInfoIdentifierEXT", DEVICE, offsetof(struct
	    device_calls, GetShaderModuleCreateInfoIdentifierEXT),
	    (PFN_vkVoidFunction)vkGetShaderModuleCreateInfoIdentifierEXT, 680, false
	    },
	{ "vkGetShaderModuleIdentifierEXT", DEVICE, offsetof(struct device_calls,
	    GetShaderModuleIdentifierEXT),
	    (PFN_vkVoidFunction)vkGetShaderModuleIdentifierEXT, 681, false },
	{ "vkGetSleepStatusLegacyNV", DEVICE, offsetof(struct device_calls,
	    GetSleepStatusLegacyNV), (PFN_vkVoidFunction)vkGetSleepStatusLegacyNV,
	    682, false },
	{ "vkGetSwapchainCounterEXT", DEVICE, offsetof(struct device_calls,
	    GetSwapchainCounterEXT), (PFN_vkVoidFunction)vkGetSwapchainCounterEXT,
	    683, false },
	{ "vkGetSwapchainImagesKHR", DEVICE, offsetof(struct device_calls,
	    GetSwapchainImagesKHR), (PFN_vkVoidFunction)vkGetSwapchainImagesKHR, 684,
	    false },
	{ "vkGetSwapchainStatusKHR", DEVICE, offsetof(struct device_calls,
	    GetSwapchainStatusKHR), (PFN_vkVoidFunction)vkGetSwapchainStatusKHR, 685,
	    false },
	{ "vkGetSwapchainTimeDomainPropertiesEXT", DEVICE, offsetof(struct
	    device_calls, GetSwapchainTimeDomainPropertiesEXT),
	    (PFN_vkVoidFunction)vkGetSwapchainTimeDomainPropertiesEXT, 686, false
	    },
	{ "vkGetSwapchainTimingPropertiesEXT", DEVICE, offsetof(struct device_calls,
	    GetSwapchainTimingPropertiesEXT),
	    (PFN_vkVoidFunction)vkGetSwapchainTimingPropertiesEXT, 687, false },
	{ "vkGetTensorMemoryRequirementsARM", DEVICE, offsetof(struct device_calls,
	    GetTensorMemoryRequirementsARM),
	    (PFN_vkVoidFunction)vkGetTensorMemoryRequirementsARM, 688, false },
	{ "vkGetTensorOpaqueCaptureDataARM", DEVICE, offsetof(struct device_calls,
	    GetTensorOpaqueCaptureDataARM),
	    (PFN_vkVoidFunction)vkGetTensorOpaqueCaptureDataARM, 689, false },
	{ "vkGetTensorOpaqueCaptureDescriptorDataARM", DEVICE, offsetof(struct
	    device_calls, GetTensorOpaqueCaptureDescriptorDataARM),
	    (PFN_vkVoidFunction)vkGetTensorOpaqueCaptureDescriptorDataARM, 690, false
	    },
	{ "vkGetTensorViewOpaqueCaptureDescriptorDataARM", DEVICE, offsetof(struct
	    device_calls, GetTensorViewOpaqueCaptureDescriptorDataARM),
	    (PFN_vkVoidFunction)vkGetTensorViewOpaqueCaptureDescriptorDataARM, 691,
	    false },
	{ "vkGetValidationCacheDataEXT", DEVICE, offsetof(struct device_calls,
	    GetValidationCacheDataEXT),
	    (PFN_vkVoidFunction)vkGetValidationCacheDataEXT, 692, false },
	{ "vkImportFenceFdKHR", DEVICE, offsetof(struct device_calls,
	    ImportFenceFdKHR), (PFN_vkVoidFunction)vkImportFenceFdKHR, 693, false
	    },
	{ "vkImportSemaphoreFdKHR", DEVICE, offsetof(struct device_calls,
	    ImportSemaphoreFdKHR), (PFN_vkVoidFunction)vkImportSemaphoreFdKHR, 694,
	    false },
	{ "vkInitializePerformanceApiINTEL", DEVICE, offsetof(struct device_calls,
	    InitializePerformanceApiINTEL),
	    (PFN_vkVoidFunction)vkInitializePerformanceApiINTEL, 695, false },
	{ "vkInvalidateMappedMemoryRanges", DEVICE, offsetof(struct device_calls,
	    InvalidateMappedMemoryRanges),
	    (PFN_vkVoidFunction)vkInvalidateMappedMemoryRanges, 696, false },
	{ "vkLatencySleepLegacyNV", DEVICE, offsetof(struct device_calls,
	    LatencySleepLegacyNV), (PFN_vkVoidFunction)vkLatencySleepLegacyNV, 697,
	    false },
	{ "vkLatencySleepNV", DEVICE, offsetof(struct device_calls, LatencySleepNV),
	    (PFN_vkVoidFunction)vkLatencySleepNV, 698, false },
	{ "vkMapMemory", DEVICE, offsetof(struct device_calls, MapMemory),
	    (PFN_vkVoidFunction)vkMapMemory, 699, false },
	{ "vkMapMemory2", DEVICE, offsetof(struct device_calls, MapMemory2),
	    (PFN_vkVoidFunction)vkMapMemory2, 701, false },
	{ "vkMapMemory2KHR", DEVICE, offsetof(struct device_calls, MapMemory2KHR),
	    (PFN_vkVoidFunction)vkMapMemory2KHR, 700, false },
	{ "vkMergePipelineCaches", DEVICE, offsetof(struct device_calls,
	    MergePipelineCaches), (PFN_vkVoidFunction)vkMergePipelineCaches, 702,
	    false },
	{ "vkMergeValidationCachesEXT", DEVICE, offsetof(struct device_calls,
	    MergeValidationCachesEXT), (PFN_vkVoidFunction)vkMergeValidationCachesEXT,
	    703, false },
	{ "vkQueueBeginDebugUtilsLabelEXT", DEVICE, offsetof(struct device_calls,
	    QueueBeginDebugUtilsLabelEXT),
	    (PFN_vkVoidFunction)vkQueueBeginDebugUtilsLabelEXT, 704, false },
	{ "vkQueueBindSparse", DEVICE, offsetof(struct device_calls, QueueBindSparse),
	    (PFN_vkVoidFunction)vkQueueBindSparse, 705, false },
	{ "vkQueueEndDebugUtilsLabelEXT", DEVICE, offsetof(struct device_calls,
	    QueueEndDebugUtilsLabelEXT),
	    (PFN_vkVoidFunction)vkQueueEndDebugUtilsLabelEXT, 706, false },
	{ "vkQueueInsertDebugUtilsLabelEXT", DEVICE, offsetof(struct device_calls,
	    QueueInsertDebugUtilsLabelEXT),
	    (PFN_vkVoidFunction)vkQueueInsertDebugUtilsLabelEXT, 707, false },
	{ "vkQueueNotifyOutOfBandLegacyNV", DEVICE, offsetof(struct device_calls,
	    QueueNotifyOutOfBandLegacyNV),
	    (PFN_vkVoidFunction)vkQueueNotifyOutOfBandLegacyNV, 708, false },
	{ "vkQueueNotifyOutOfBandNV", DEVICE, offsetof(struct device_calls,
	    QueueNotifyOutOfBandNV), (PFN_vkVoidFunction)vkQueueNotifyOutOfBandNV,
	    709, false },
	{ "vkQueuePresentKHR", DEVICE, offsetof(struct device_calls, QueuePresentKHR),
	    (PFN_vkVoidFunction)vkQueuePresentKHR, 710, false },
	{ "vkQueueSetPerfHintQCOM", DEVICE, offsetof(struct device_calls,
	    QueueSetPerfHintQCOM), (PFN_vkVoidFunction)vkQueueSetPerfHintQCOM, 711,
	    false },
	{ "vkQueueSetPerformanceConfigurationINTEL", DEVICE, offsetof(struct
	    device_calls, QueueSetPerformanceConfigurationINTEL),
	    (PFN_vkVoidFunction)vkQueueSetPerformanceConfigurationINTEL, 712, false
	    },
	{ "vkQueueSubmit", DEVICE, offsetof(struct device_calls, QueueSubmit),
	    (PFN_vkVoidFunction)vkQueueSubmit, 713, false },
	{ "vkQueueSubmit2", DEVICE, offsetof(struct device_calls, QueueSubmit2),
	    (PFN_vkVoidFunction)vkQueueSubmit2, 715, false },
	{ "vkQueueSubmit2KHR", DEVICE, offsetof(struct device_calls, QueueSubmit2KHR),
	    (PFN_vkVoidFunction)vkQueueSubmit2KHR, 714, false },
	{ "vkQueueWaitIdle", DEVICE, offsetof(struct device_calls, QueueWaitIdle),
	    (PFN_vkVoidFunction)vkQueueWaitIdle, 716, false },
	{ "vkRegisterCustomBorderColorEXT", DEVICE, offsetof(struct device_calls,
	    RegisterCustomBorderColorEXT),
	    (PFN_vkVoidFunction)vkRegisterCustomBorderColorEXT, 717, false },
	{ "vkRegisterDeviceEventEXT", DEVICE, offsetof(struct device_calls,
	    RegisterDeviceEventEXT), (PFN_vkVoidFunction)vkRegisterDeviceEventEXT,
	    718, false },
	{ "vkRegisterDisplayEventEXT", DEVICE, offsetof(struct device_calls,
	    RegisterDisplayEventEXT), (PFN_vkVoidFunction)vkRegisterDisplayEventEXT,
	    719, false },
	{ "vkReleaseCapturedPipelineDataKHR", DEVICE, offsetof(struct device_calls,
	    ReleaseCapturedPipelineDataKHR),
	    (PFN_vkVoidFunction)vkReleaseCapturedPipelineDataKHR, 720, false },
	{ "vkReleaseDisplayEXT", PHYSICAL, offsetof(struct driver_calls,
	    ReleaseDisplayEXT), (PFN_vkVoidFunction)vkReleaseDisplayEXT, 721, false
	    },
	{ "vkReleasePerformanceConfigurationINTEL", DEVICE, offsetof(struct
	    device_calls, ReleasePerformanceConfigurationINTEL),
	    (PFN_vkVoidFunction)vkReleasePerformanceConfigurationINTEL, 722, false
	    },
	{ "vkReleaseProfilingLockKHR", DEVICE, offsetof(struct device_calls,
	    ReleaseProfilingLockKHR), (PFN_vkVoidFunction)vkReleaseProfilingLockKHR,
	    723, false },
	{ "vkReleaseSwapchainImagesEXT", DEVICE, offsetof(struct device_calls,
	    ReleaseSwapchainImagesEXT),
	    (PFN_vkVoidFunction)vkReleaseSwapchainImagesEXT, 725, false },
	{ "vkReleaseSwapchainImagesKHR", DEVICE, offsetof(struct device_calls,
	    ReleaseSwapchainImagesKHR),
	    (PFN_vkVoidFunction)vkReleaseSwapchainImagesKHR, 724, false },
	{ "vkResetCommandBuffer", DEVICE, offsetof(struct device_calls,
	    ResetCommandBuffer), (PFN_vkVoidFunction)vkResetCommandBuffer, 726, false
	    },
	{ "vkResetCommandPool", DEVICE, offsetof(struct device_calls,
	    ResetCommandPool), (PFN_vkVoidFunction)vkResetCommandPool, 727, false
	    },
	{ "vkResetDescriptorPool", DEVICE, offsetof(struct device_calls,
	    ResetDescriptorPool), (PFN_vkVoidFunction)vkResetDescriptorPool, 728,
	    false },
	{ "vkResetEvent", DEVICE, offsetof(struct device_calls, ResetEvent),
	    (PFN_vkVoidFunction)vkResetEvent, 729, false },
	{ "vkResetFences", DEVICE, offsetof(struct device_calls, ResetFences),
	    (PFN_vkVoidFunction)vkResetFences, 730, false },
	{ "vkResetGpaSessionAMD", DEVICE, offsetof(struct device_calls,
	    ResetGpaSessionAMD), (PFN_vkVoidFunction)vkResetGpaSessionAMD, 731, false
	    },
	{ "vkResetQueryPool", DEVICE, offsetof(struct device_calls, ResetQueryPool),
	    (PFN_vkVoidFunction)vkResetQueryPool, 733, false },
	{ "vkResetQueryPoolEXT", DEVICE, offsetof(struct device_calls,
	    ResetQueryPoolEXT), (PFN_vkVoidFunction)vkResetQueryPoolEXT, 732, false
	    },
	{ "vkRestoreApplicationDriverStateNV", PHYSICAL, offsetof(struct driver_calls,
	    RestoreApplicationDriverStateNV),
	    (PFN_vkVoidFunction)vkRestoreApplicationDriverStateNV, 734, false },
	{ "vkSetDebugUtilsObjectNameEXT", DEVICE, offsetof(struct device_calls,
	    SetDebugUtilsObjectNameEXT),
	    (PFN_vkVoidFunction)vkSetDebugUtilsObjectNameEXT, 735, true },
	{ "vkSetDebugUtilsObjectTagEXT", DEVICE, offsetof(struct device_calls,
	    SetDebugUtilsObjectTagEXT),
	    (PFN_vkVoidFunction)vkSetDebugUtilsObjectTagEXT, 736, true },
	{ "vkSetDeviceMemoryPriorityEXT", DEVICE, offsetof(struct device_calls,
	    SetDeviceMemoryPriorityEXT),
	    (PFN_vkVoidFunction)vkSetDeviceMemoryPriorityEXT, 737, false },
	{ "vkSetEvent", DEVICE, offsetof(struct device_calls, SetEvent),
	    (PFN_vkVoidFunction)vkSetEvent, 738, false },
	{ "vkSetGpaDeviceClockModeAMD", DEVICE, offsetof(struct device_calls,
	    SetGpaDeviceClockModeAMD), (PFN_vkVoidFunction)vkSetGpaDeviceClockModeAMD,
	    739, false },
	{ "vkSetHdrMetadataEXT", DEVICE, offsetof(struct device_calls,
	    SetHdrMetadataEXT), (PFN_vkVoidFunction)vkSetHdrMetadataEXT, 740, false
	    },
	{ "vkSetLatencyMarkerLegacyNV", DEVICE, offsetof(struct device_calls,
	    SetLatencyMarkerLegacyNV), (PFN_vkVoidFunction)vkSetLatencyMarkerLegacyNV,
	    741, false },
	{ "vkSetLatencyMarkerNV", DEVICE, offsetof(struct device_calls,
	    SetLatencyMarkerNV), (PFN_vkVoidFunction)vkSetLatencyMarkerNV, 742, false
	    },
	{ "vkSetLatencySleepModeLegacyNV", DEVICE, offsetof(struct device_calls,
	    SetLatencySleepModeLegacyNV),
	    (PFN_vkVoidFunction)vkSetLatencySleepModeLegacyNV, 743, false },
	{ "vkSetLatencySleepModeNV", DEVICE, offsetof(struct device_calls,
	    SetLatencySleepModeNV), (PFN_vkVoidFunction)vkSetLatencySleepModeNV, 744,
	    false },
	{ "vkSetLocalDimmingAMD", DEVICE, offsetof(struct device_calls,
	    SetLocalDimmingAMD), (PFN_vkVoidFunction)vkSetLocalDimmingAMD, 745, false
	    },
	{ "vkSetPrivateData", DEVICE, offsetof(struct device_calls, SetPrivateData),
	    (PFN_vkVoidFunction)vkSetPrivateData, 747, false },
	{ "vkSetPrivateDataEXT", DEVICE, offsetof(struct device_calls,
	    SetPrivateDataEXT), (PFN_vkVoidFunction)vkSetPrivateDataEXT, 746, false
	    },
	{ "vkSetSwapchainPresentTimingQueueSizeEXT", DEVICE, offsetof(struct
	    device_calls, SetSwapchainPresentTimingQueueSizeEXT),
	    (PFN_vkVoidFunction)vkSetSwapchainPresentTimingQueueSizeEXT, 748, false
	    },
	{ "vkShutdownLatencyDeviceLegacyNV", DEVICE, offsetof(struct device_calls,
	    ShutdownLatencyDeviceLegacyNV),
	    (PFN_vkVoidFunction)vkShutdownLatencyDeviceLegacyNV, 749, false },
	{ "vkSignalSemaphore", DEVICE, offsetof(struct device_calls, SignalSemaphore),
	    (PFN_vkVoidFunction)vkSignalSemaphore, 751, false },
	{ "vkSignalSemaphoreKHR", DEVICE, offsetof(struct device_calls,
	    SignalSemaphoreKHR), (PFN_vkVoidFunction)vkSignalSemaphoreKHR, 750, false
	    },
	{ "vkSubmitDebugUtilsMessageEXT", INSTANCE, offsetof(struct driver_calls,
	    SubmitDebugUtilsMessageEXT),
	    (PFN_vkVoidFunction)vkSubmitDebugUtilsMessageEXT, 752, true },
	{ "vkTransitionImageLayout", DEVICE, offsetof(struct device_calls,
	    TransitionImageLayout), (PFN_vkVoidFunction)vkTransitionImageLayout, 754,
	    false },
	{ "vkTransitionImageLayoutEXT", DEVICE, offsetof(struct device_calls,
	    TransitionImageLayoutEXT), (PFN_vkVoidFunction)vkTransitionImageLayoutEXT,
	    753, false },
	{ "vkTrimCommandPool", DEVICE, offsetof(struct device_calls, TrimCommandPool),
	    (PFN_vkVoidFunction)vkTrimCommandPool, 756, false },
	{ "vkTrimCommandPoolKHR", DEVICE, offsetof(struct device_calls,
	    TrimCommandPoolKHR), (PFN_vkVoidFunction)vkTrimCommandPoolKHR, 755, false
	    },
	{ "vkUninitializePerformanceApiINTEL", DEVICE, offsetof(struct device_calls,
	    UninitializePerformanceApiINTEL),
	    (PFN_vkVoidFunction)vkUninitializePerformanceApiINTEL, 757, false },
	{ "vkUnmapMemory", DEVICE, offsetof(struct device_calls, UnmapMemory),
	    (PFN_vkVoidFunction)vkUnmapMemory, 758, false },
	{ "vkUnmapMemory2", DEVICE, offsetof(struct device_calls, UnmapMemory2),
	    (PFN_vkVoidFunction)vkUnmapMemory2, 760, false },
	{ "vkUnmapMemory2KHR", DEVICE, offsetof(struct device_calls, UnmapMemory2KHR),
	    (PFN_vkVoidFunction)vkUnmapMemory2KHR, 759, false },
	{ "vkUnregisterCustomBorderColorEXT", DEVICE, offsetof(struct device_calls,
	    UnregisterCustomBorderColorEXT),
	    (PFN_vkVoidFunction)vkUnregisterCustomBorderColorEXT, 761, false },
	{ "vkUpdateDescriptorSetWithTemplate", DEVICE, offsetof(struct device_calls,
	    UpdateDescriptorSetWithTemplate),
	    (PFN_vkVoidFunction)vkUpdateDescriptorSetWithTemplate, 763, false },
	{ "vkUpdateDescriptorSetWithTemplateKHR", DEVICE, offsetof(struct
	    device_calls, UpdateDescriptorSetWithTemplateKHR),
	    (PFN_vkVoidFunction)vkUpdateDescriptorSetWithTemplateKHR, 762, false
	    },
	{ "vkUpdateDescriptorSets", DEVICE, offsetof(struct device_calls,
	    UpdateDescriptorSets), (PFN_vkVoidFunction)vkUpdateDescriptorSets, 764,
	    false },
	{ "vkUpdateIndirectExecutionSetPipelineEXT", DEVICE, offsetof(struct
	    device_calls, UpdateIndirectExecutionSetPipelineEXT),
	    (PFN_vkVoidFunction)vkUpdateIndirectExecutionSetPipelineEXT, 765, false
	    },
	{ "vkUpdateIndirectExecutionSetShaderEXT", DEVICE, offsetof(struct
	    device_calls, UpdateIndirectExecutionSetShaderEXT),
	    (PFN_vkVoidFunction)vkUpdateIndirectExecutionSetShaderEXT, 766, false
	    },
	{ "vkWaitForFences", DEVICE, offsetof(struct device_calls, WaitForFences),
	    (PFN_vkVoidFunction)vkWaitForFences, 767, false },
	{ "vkWaitForPresent2KHR", DEVICE, offsetof(struct device_calls,
	    WaitForPresent2KHR), (PFN_vkVoidFunction)vkWaitForPresent2KHR, 768, false
	    },
	{ "vkWaitForPresentKHR", DEVICE, offsetof(struct device_calls,
	    WaitForPresentKHR), (PFN_vkVoidFunction)vkWaitForPresentKHR, 769, false
	    },
	{ "vkWaitSemaphores", DEVICE, offsetof(struct device_calls, WaitSemaphores),
	    (PFN_vkVoidFunction)vkWaitSemaphores, 771, false },
	{ "vkWaitSemaphoresKHR", DEVICE, offsetof(struct device_calls,
	    WaitSemaphoresKHR), (PFN_vkVoidFunction)vkWaitSemaphoresKHR, 770, false
	    },
	{ "vkWriteAccelerationStructuresPropertiesKHR", DEVICE, offsetof(struct
	    device_calls, WriteAccelerationStructuresPropertiesKHR),
	    (PFN_vkVoidFunction)vkWriteAccelerationStructuresPropertiesKHR, 772, false
	    },
	{ "vkWriteMicromapsPropertiesEXT", DEVICE, offsetof(struct device_calls,
	    WriteMicromapsPropertiesEXT),
	    (PFN_vkVoidFunction)vkWriteMicromapsPropertiesEXT, 773, false },
	{ "vkWriteResourceDescriptorsEXT", DEVICE, offsetof(struct device_calls,
	    WriteResourceDescriptorsEXT),
	    (PFN_vkVoidFunction)vkWriteResourceDescriptorsEXT, 774, false },
	{ "vkWriteSamplerDescriptorsEXT", DEVICE, offsetof(struct device_calls,
	    WriteSamplerDescriptorsEXT),
	    (PFN_vkVoidFunction)vkWriteSamplerDescriptorsEXT, 775, false },
};
const int ncalls = sizeof(calls) / sizeof(*calls);

const char *const instance_extensions[] = {
	"VK_EXT_acquire_drm_display",
	"VK_EXT_acquire_xlib_display",
	"VK_EXT_debug_report",
	"VK_EXT_debug_utils",
	"VK_EXT_direct_mode_display",
	"VK_EXT_display_surface_counter",
	"VK_EXT_headless_surface",
	"VK_EXT_layer_settings",
	"VK_EXT_surface_maintenance1",
	"VK_EXT_swapchain_colorspace",
	"VK_EXT_validation_features",
	"VK_EXT_validation_flags",
	"VK_GOOGLE_surfaceless_query",
	"VK_KHR_device_group_creation",
	"VK_KHR_display",
	"VK_KHR_external_fence_capabilities",
	"VK_KHR_external_memory_capabilities",
	"VK_KHR_external_semaphore_capabilities",
	"VK_KHR_get_display_properties2",
	"VK_KHR_get_physical_device_properties2",
	"VK_KHR_get_surface_capabilities2",
	"VK_KHR_portability_enumeration",
	"VK_KHR_surface",
	"VK_KHR_surface_maintenance1",
	"VK_KHR_surface_protected_capabilities",
	"VK_KHR_wayland_surface",
	"VK_KHR_xcb_surface",
	"VK_KHR_xlib_surface",
	"VK_LUNARG_direct_driver_loading",
	"VK_NV_application_driver_state",
	"VK_NV_display_stereo",
	"VK_NV_external_memory_capabilities",
	NULL
};
const struct part_size part_sizes[] = {
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_GENERATED_COMMANDS_FEATURES_NV,
	    sizeof(VkPhysicalDeviceDeviceGeneratedCommandsFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PUSH_CONSTANT_BANK_FEATURES_NV,
	    sizeof(VkPhysicalDevicePushConstantBankFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_GENERATED_COMMANDS_COMPUTE_FEATURES_NV, sizeof(VkPhysicalDeviceDeviceGeneratedCommandsComputeFeaturesNV) },
	{ VK_STRUCTURE_TYPE_DEVICE_PRIVATE_DATA_CREATE_INFO,
	    sizeof(VkDevicePrivateDataCreateInfo) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIVATE_DATA_FEATURES,
	    sizeof(VkPhysicalDevicePrivateDataFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIVATE_DATA_BASE_HANDLE_FEATURES_NV,
	    sizeof(VkPhysicalDevicePrivateDataBaseHandleFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CLUSTER_ACCELERATION_STRUCTURE_FEATURES_NV, sizeof(VkPhysicalDeviceClusterAccelerationStructureFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
	    sizeof(VkPhysicalDeviceFeatures2) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VARIABLE_POINTERS_FEATURES,
	    sizeof(VkPhysicalDeviceVariablePointersFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES,
	    sizeof(VkPhysicalDeviceMultiviewFeatures) },
	{ VK_STRUCTURE_TYPE_DEVICE_GROUP_DEVICE_CREATE_INFO,
	    sizeof(VkDeviceGroupDeviceCreateInfo) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR,
	    sizeof(VkPhysicalDevicePresentIdFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_2_FEATURES_KHR,
	    sizeof(VkPhysicalDevicePresentId2FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR,
	    sizeof(VkPhysicalDevicePresentWaitFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_2_FEATURES_KHR,
	    sizeof(VkPhysicalDevicePresentWait2FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_TIMING_FEATURES_EXT,
	    sizeof(VkPhysicalDevicePresentTimingFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES,
	    sizeof(VkPhysicalDevice16BitStorageFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_EXTENDED_TYPES_FEATURES,
	    sizeof(VkPhysicalDeviceShaderSubgroupExtendedTypesFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES,
	    sizeof(VkPhysicalDeviceSamplerYcbcrConversionFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROTECTED_MEMORY_FEATURES,
	    sizeof(VkPhysicalDeviceProtectedMemoryFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BLEND_OPERATION_ADVANCED_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceBlendOperationAdvancedFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTI_DRAW_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceMultiDrawFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INLINE_UNIFORM_BLOCK_FEATURES,
	    sizeof(VkPhysicalDeviceInlineUniformBlockFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES,
	    sizeof(VkPhysicalDeviceMaintenance4Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES,
	    sizeof(VkPhysicalDeviceMaintenance5Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_FEATURES,
	    sizeof(VkPhysicalDeviceMaintenance6Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_7_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceMaintenance7FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_8_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceMaintenance8FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_9_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceMaintenance9FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_11_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceMaintenance11FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_10_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceMaintenance10FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_12_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceMaintenance12FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DRAW_PARAMETERS_FEATURES,
	    sizeof(VkPhysicalDeviceShaderDrawParametersFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES,
	    sizeof(VkPhysicalDeviceShaderFloat16Int8Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_QUERY_RESET_FEATURES,
	    sizeof(VkPhysicalDeviceHostQueryResetFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ELAPSED_TIMER_QUERY_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceElapsedTimerQueryFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GLOBAL_PRIORITY_QUERY_FEATURES,
	    sizeof(VkPhysicalDeviceGlobalPriorityQueryFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_MEMORY_REPORT_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDeviceMemoryReportFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_DEVICE_DEVICE_MEMORY_REPORT_CREATE_INFO_EXT,
	    sizeof(VkDeviceDeviceMemoryReportCreateInfoEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES,
	    sizeof(VkPhysicalDeviceDescriptorIndexingFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES,
	    sizeof(VkPhysicalDeviceTimelineSemaphoreFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_8BIT_STORAGE_FEATURES,
	    sizeof(VkPhysicalDevice8BitStorageFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CONDITIONAL_RENDERING_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceConditionalRenderingFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES,
	    sizeof(VkPhysicalDeviceVulkanMemoryModelFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_INT64_FEATURES,
	    sizeof(VkPhysicalDeviceShaderAtomicInt64Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_FLOAT_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderAtomicFloatFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_FLOAT_2_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderAtomicFloat2FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES,
	    sizeof(VkPhysicalDeviceVertexAttributeDivisorFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ASTC_DECODE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceASTCDecodeFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceTransformFeedbackFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_REPRESENTATIVE_FRAGMENT_TEST_FEATURES_NV,
	    sizeof(VkPhysicalDeviceRepresentativeFragmentTestFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXCLUSIVE_SCISSOR_FEATURES_NV,
	    sizeof(VkPhysicalDeviceExclusiveScissorFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CORNER_SAMPLED_IMAGE_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCornerSampledImageFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COMPUTE_SHADER_DERIVATIVES_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceComputeShaderDerivativesFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_IMAGE_FOOTPRINT_FEATURES_NV,
	    sizeof(VkPhysicalDeviceShaderImageFootprintFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEDICATED_ALLOCATION_IMAGE_ALIASING_FEATURES_NV, sizeof(VkPhysicalDeviceDedicatedAllocationImageAliasingFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COPY_MEMORY_INDIRECT_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceCopyMemoryIndirectFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COPY_MEMORY_INDIRECT_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCopyMemoryIndirectFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_DECOMPRESSION_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceMemoryDecompressionFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADING_RATE_IMAGE_FEATURES_NV,
	    sizeof(VkPhysicalDeviceShadingRateImageFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INVOCATION_MASK_FEATURES_HUAWEI,
	    sizeof(VkPhysicalDeviceInvocationMaskFeaturesHUAWEI) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_NV,
	    sizeof(VkPhysicalDeviceMeshShaderFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceMeshShaderFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceAccelerationStructureFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceRayTracingPipelineFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceRayQueryFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_MAINTENANCE_1_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceRayTracingMaintenance1FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_DEVICE_MEMORY_OVERALLOCATION_CREATE_INFO_AMD,
	    sizeof(VkDeviceMemoryOverallocationCreateInfoAMD) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceFragmentDensityMapFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_2_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceFragmentDensityMap2FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceFragmentDensityMapOffsetFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SCALAR_BLOCK_LAYOUT_FEATURES,
	    sizeof(VkPhysicalDeviceScalarBlockLayoutFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFORM_BUFFER_STANDARD_LAYOUT_FEATURES,
	    sizeof(VkPhysicalDeviceUniformBufferStandardLayoutFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_ENABLE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDepthClipEnableFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PRIORITY_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceMemoryPriorityFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PAGEABLE_DEVICE_LOCAL_MEMORY_FEATURES_EXT,
	    sizeof(VkPhysicalDevicePageableDeviceLocalMemoryFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES,
	    sizeof(VkPhysicalDeviceBufferDeviceAddressFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceBufferDeviceAddressFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGELESS_FRAMEBUFFER_FEATURES,
	    sizeof(VkPhysicalDeviceImagelessFramebufferFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TEXTURE_COMPRESSION_ASTC_HDR_FEATURES,
	    sizeof(VkPhysicalDeviceTextureCompressionASTCHDRFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCooperativeMatrixFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_YCBCR_IMAGE_ARRAYS_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceYcbcrImageArraysFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_YCBCR_IMAGE_MIPMAPS_FEATURES_NV,
	    sizeof(VkPhysicalDeviceYcbcrImageMipmapsFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_BARRIER_FEATURES_NV,
	    sizeof(VkPhysicalDevicePresentBarrierFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PERFORMANCE_QUERY_FEATURES_KHR,
	    sizeof(VkPhysicalDevicePerformanceQueryFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COVERAGE_REDUCTION_MODE_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCoverageReductionModeFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_INTEGER_FUNCTIONS_2_FEATURES_INTEL,
	    sizeof(VkPhysicalDeviceShaderIntegerFunctions2FeaturesINTEL) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CLOCK_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderClockFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INDEX_TYPE_UINT8_FEATURES,
	    sizeof(VkPhysicalDeviceIndexTypeUint8Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SM_BUILTINS_FEATURES_NV,
	    sizeof(VkPhysicalDeviceShaderSMBuiltinsFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SEPARATE_DEPTH_STENCIL_LAYOUTS_FEATURES,
	    sizeof(VkPhysicalDeviceSeparateDepthStencilLayoutsFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVE_TOPOLOGY_LIST_RESTART_FEATURES_EXT, sizeof(VkPhysicalDevicePrimitiveTopologyListRestartFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR, sizeof(VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES, sizeof(VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TEXEL_BUFFER_ALIGNMENT_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceTexelBufferAlignmentFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES,
	    sizeof(VkPhysicalDeviceSubgroupSizeControlFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES,
	    sizeof(VkPhysicalDeviceLineRasterizationFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES,
	    sizeof(VkPhysicalDevicePipelineCreationCacheControlFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
	    sizeof(VkPhysicalDeviceVulkan11Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
	    sizeof(VkPhysicalDeviceVulkan12Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
	    sizeof(VkPhysicalDeviceVulkan13Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
	    sizeof(VkPhysicalDeviceVulkan14Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COHERENT_MEMORY_FEATURES_AMD,
	    sizeof(VkPhysicalDeviceCoherentMemoryFeaturesAMD) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GPA_FEATURES_AMD,
	    sizeof(VkPhysicalDeviceGpaFeaturesAMD) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceCustomBorderColorFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BORDER_COLOR_SWIZZLE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceBorderColorSwizzleFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceExtendedDynamicStateFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_2_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceExtendedDynamicState2FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceExtendedDynamicState3FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_FLAGS_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceExtendedFlagsFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PARTITIONED_ACCELERATION_STRUCTURE_FEATURES_NV, sizeof(VkPhysicalDevicePartitionedAccelerationStructureFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DIAGNOSTICS_CONFIG_FEATURES_NV,
	    sizeof(VkPhysicalDeviceDiagnosticsConfigFeaturesNV) },
	{ VK_STRUCTURE_TYPE_DEVICE_DIAGNOSTICS_CONFIG_CREATE_INFO_NV,
	    sizeof(VkDeviceDiagnosticsConfigCreateInfoNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ZERO_INITIALIZE_WORKGROUP_MEMORY_FEATURES,
	    sizeof(VkPhysicalDeviceZeroInitializeWorkgroupMemoryFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_UNIFORM_CONTROL_FLOW_FEATURES_KHR, sizeof(VkPhysicalDeviceShaderSubgroupUniformControlFlowFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceRobustness2FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ROBUSTNESS_FEATURES,
	    sizeof(VkPhysicalDeviceImageRobustnessFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_WORKGROUP_MEMORY_EXPLICIT_LAYOUT_FEATURES_KHR, sizeof(VkPhysicalDeviceWorkgroupMemoryExplicitLayoutFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_4444_FORMATS_FEATURES_EXT,
	    sizeof(VkPhysicalDevice4444FormatsFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBPASS_SHADING_FEATURES_HUAWEI,
	    sizeof(VkPhysicalDeviceSubpassShadingFeaturesHUAWEI) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CLUSTER_CULLING_SHADER_FEATURES_HUAWEI,
	    sizeof(VkPhysicalDeviceClusterCullingShaderFeaturesHUAWEI) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_IMAGE_ATOMIC_INT64_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderImageAtomicInt64FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceFragmentShadingRateFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_TERMINATE_INVOCATION_FEATURES,
	    sizeof(VkPhysicalDeviceShaderTerminateInvocationFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_ENUMS_FEATURES_NV,
	    sizeof(VkPhysicalDeviceFragmentShadingRateEnumsFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_2D_VIEW_OF_3D_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceImage2DViewOf3DFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_SLICED_VIEW_OF_3D_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceImageSlicedViewOf3DFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ATTACHMENT_FEEDBACK_LOOP_DYNAMIC_STATE_FEATURES_EXT, sizeof(VkPhysicalDeviceAttachmentFeedbackLoopDynamicStateFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LEGACY_VERTEX_ATTRIBUTES_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceLegacyVertexAttributesFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceMutableDescriptorTypeFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_CONTROL_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDepthClipControlFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ZERO_INITIALIZE_DEVICE_MEMORY_FEATURES_EXT, sizeof(VkPhysicalDeviceZeroInitializeDeviceMemoryFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_RESOLVE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceCustomResolveFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_GENERATED_COMMANDS_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDeviceGeneratedCommandsFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLAMP_CONTROL_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDepthClampControlFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_INPUT_DYNAMIC_STATE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceVertexInputDynamicStateFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_MEMORY_RDMA_FEATURES_NV,
	    sizeof(VkPhysicalDeviceExternalMemoryRDMAFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_RELAXED_EXTENDED_INSTRUCTION_FEATURES_KHR, sizeof(VkPhysicalDeviceShaderRelaxedExtendedInstructionFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COLOR_WRITE_ENABLE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceColorWriteEnableFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES,
	    sizeof(VkPhysicalDeviceSynchronization2Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_FEATURES,
	    sizeof(VkPhysicalDeviceHostImageCopyFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVES_GENERATED_QUERY_FEATURES_EXT,
	    sizeof(VkPhysicalDevicePrimitivesGeneratedQueryFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LEGACY_DITHERING_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceLegacyDitheringFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTISAMPLED_RENDER_TO_SINGLE_SAMPLED_FEATURES_EXT, sizeof(VkPhysicalDeviceMultisampledRenderToSingleSampledFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTISAMPLED_RENDER_TO_SWAPCHAIN_FEATURES_EXT, sizeof(VkPhysicalDeviceMultisampledRenderToSwapchainFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROTECTED_ACCESS_FEATURES,
	    sizeof(VkPhysicalDevicePipelineProtectedAccessFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INHERITED_VIEWPORT_SCISSOR_FEATURES_NV,
	    sizeof(VkPhysicalDeviceInheritedViewportScissorFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_YCBCR_2_PLANE_444_FORMATS_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceYcbcr2Plane444FormatsFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceProvokingVertexFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDescriptorBufferFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_INTEGER_DOT_PRODUCT_FEATURES,
	    sizeof(VkPhysicalDeviceShaderIntegerDotProductFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_BARYCENTRIC_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FMA_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderFmaFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_MOTION_BLUR_FEATURES_NV,
	    sizeof(VkPhysicalDeviceRayTracingMotionBlurFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_VALIDATION_FEATURES_NV,
	    sizeof(VkPhysicalDeviceRayTracingValidationFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_LINEAR_SWEPT_SPHERES_FEATURES_NV, sizeof(VkPhysicalDeviceRayTracingLinearSweptSpheresFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RGBA10X6_FORMATS_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceRGBA10X6FormatsFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES,
	    sizeof(VkPhysicalDeviceDynamicRenderingFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_VIEW_MIN_LOD_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceImageViewMinLodFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_FEATURES_EXT, sizeof(VkPhysicalDeviceRasterizationOrderAttachmentAccessFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINEAR_COLOR_ATTACHMENT_FEATURES_NV,
	    sizeof(VkPhysicalDeviceLinearColorAttachmentFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_BINARY_FEATURES_KHR,
	    sizeof(VkPhysicalDevicePipelineBinaryFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_DEVICE_PIPELINE_BINARY_INTERNAL_CACHE_CONTROL_KHR,
	    sizeof(VkDevicePipelineBinaryInternalCacheControlKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DATA_GRAPH_NEURAL_ACCELERATOR_STATISTICS_FEATURES_ARM, sizeof(VkPhysicalDeviceDataGraphNeuralAcceleratorStatisticsFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_SET_HOST_MAPPING_FEATURES_VALVE, sizeof(VkPhysicalDeviceDescriptorSetHostMappingFeaturesVALVE) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_NESTED_COMMAND_BUFFER_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceNestedCommandBufferFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_MODULE_IDENTIFIER_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderModuleIdentifierFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_COMPRESSION_CONTROL_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceImageCompressionControlFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_COMPRESSION_CONTROL_SWAPCHAIN_FEATURES_EXT, sizeof(VkPhysicalDeviceImageCompressionControlSwapchainFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBPASS_MERGE_FEEDBACK_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceSubpassMergeFeedbackFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPACITY_MICROMAP_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceOpacityMicromapFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPACITY_MICROMAP_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceOpacityMicromapFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROPERTIES_FEATURES_EXT,
	    sizeof(VkPhysicalDevicePipelinePropertiesFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_EARLY_AND_LATE_FRAGMENT_TESTS_FEATURES_AMD, sizeof(VkPhysicalDeviceShaderEarlyAndLateFragmentTestsFeaturesAMD) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_EARLY_AND_LATE_FRAGMENT_TESTS_FEATURES_EXT, sizeof(VkPhysicalDeviceShaderEarlyAndLateFragmentTestsFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_NON_SEAMLESS_CUBE_MAP_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceNonSeamlessCubeMapFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES,
	    sizeof(VkPhysicalDevicePipelineRobustnessFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_MULTIPLE_WAIT_QUEUES_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceShaderMultipleWaitQueuesFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_PROCESSING_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceImageProcessingFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TILE_PROPERTIES_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceTilePropertiesFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_AMIGO_PROFILING_FEATURES_SEC,
	    sizeof(VkPhysicalDeviceAmigoProfilingFeaturesSEC) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ATTACHMENT_FEEDBACK_LOOP_LAYOUT_FEATURES_EXT, sizeof(VkPhysicalDeviceAttachmentFeedbackLoopLayoutFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ADDRESS_BINDING_REPORT_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceAddressBindingReportFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPTICAL_FLOW_FEATURES_NV,
	    sizeof(VkPhysicalDeviceOpticalFlowFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceFaultFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_APPLICATION_DRIVER_STATE_FEATURES_NV,
	    sizeof(VkPhysicalDeviceApplicationDriverStateFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceFaultFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_LIBRARY_GROUP_HANDLES_FEATURES_KHR, sizeof(VkPhysicalDevicePipelineLibraryGroupHandlesFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CORE_BUILTINS_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceShaderCoreBuiltinsFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAME_BOUNDARY_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceFrameBoundaryFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_FEATURES_EXT, sizeof(VkPhysicalDeviceDynamicRenderingUnusedAttachmentsFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INTERNALLY_SYNCHRONIZED_QUEUES_FEATURES_KHR, sizeof(VkPhysicalDeviceInternallySynchronizedQueuesFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceSwapchainMaintenance1FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_BIAS_CONTROL_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDepthBiasControlFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_INVOCATION_REORDER_FEATURES_EXT, sizeof(VkPhysicalDeviceRayTracingInvocationReorderFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_INVOCATION_REORDER_FEATURES_NV, sizeof(VkPhysicalDeviceRayTracingInvocationReorderFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_SPARSE_ADDRESS_SPACE_FEATURES_NV,
	    sizeof(VkPhysicalDeviceExtendedSparseAddressSpaceFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_PER_VIEW_VIEWPORTS_FEATURES_QCOM, sizeof(VkPhysicalDeviceMultiviewPerViewViewportsFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_POSITION_FETCH_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_PER_VIEW_RENDER_AREAS_FEATURES_QCOM, sizeof(VkPhysicalDeviceMultiviewPerViewRenderAreasFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_OBJECT_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderObjectFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_TILE_IMAGE_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderTileImageFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceCooperativeMatrixFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_CONVERSION_FEATURES_QCOM, sizeof(VkPhysicalDeviceCooperativeMatrixConversionFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ANTI_LAG_FEATURES_AMD,
	    sizeof(VkPhysicalDeviceAntiLagFeaturesAMD) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TILE_MEMORY_HEAP_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceTileMemoryHeapFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUBIC_CLAMP_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceCubicClampFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_YCBCR_DEGAMMA_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceYcbcrDegammaFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUBIC_WEIGHTS_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceCubicWeightsFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_PROCESSING_2_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceImageProcessing2FeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_PROCESSING_3_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceImageProcessing3FeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_POOL_OVERALLOCATION_FEATURES_NV, sizeof(VkPhysicalDeviceDescriptorPoolOverallocationFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PER_STAGE_DESCRIPTOR_SET_FEATURES_NV,
	    sizeof(VkPhysicalDevicePerStageDescriptorSetFeaturesNV) },
	{ VK_STRUCTURE_TYPE_DEVICE_QUEUE_SHADER_CORE_CONTROL_CREATE_INFO_ARM,
	    sizeof(VkDeviceQueueShaderCoreControlCreateInfoARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SCHEDULING_CONTROLS_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceSchedulingControlsFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RELAXED_LINE_RASTERIZATION_FEATURES_IMG,
	    sizeof(VkPhysicalDeviceRelaxedLineRasterizationFeaturesIMG) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RENDER_PASS_STRIPED_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceRenderPassStripedFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_OPACITY_MICROMAP_FEATURES_ARM,
	    sizeof(VkPhysicalDevicePipelineOpacityMicromapFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_MAXIMAL_RECONVERGENCE_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderMaximalReconvergenceFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_ROTATE_FEATURES,
	    sizeof(VkPhysicalDeviceShaderSubgroupRotateFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_EXPECT_ASSUME_FEATURES,
	    sizeof(VkPhysicalDeviceShaderExpectAssumeFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT_CONTROLS_2_FEATURES,
	    sizeof(VkPhysicalDeviceShaderFloatControls2Features) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES,
	    sizeof(VkPhysicalDeviceDynamicRenderingLocalReadFeatures) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_QUAD_CONTROL_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderQuadControlFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_FLOAT16_VECTOR_FEATURES_NV,
	    sizeof(VkPhysicalDeviceShaderAtomicFloat16VectorFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAP_MEMORY_PLACED_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceMapMemoryPlacedFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_BFLOAT16_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderBfloat16FeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAW_ACCESS_CHAINS_FEATURES_NV,
	    sizeof(VkPhysicalDeviceRawAccessChainsFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COMMAND_BUFFER_INHERITANCE_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCommandBufferInheritanceFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ALIGNMENT_CONTROL_FEATURES_MESA,
	    sizeof(VkPhysicalDeviceImageAlignmentControlFeaturesMESA) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_REPLICATED_COMPOSITES_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderReplicatedCompositesFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_MODE_FIFO_LATEST_READY_FEATURES_KHR, sizeof(VkPhysicalDevicePresentModeFifoLatestReadyFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_2_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCooperativeMatrix2FeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_DECODE_VECTOR_FEATURES_NV, sizeof(VkPhysicalDeviceCooperativeMatrixDecodeVectorFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HDR_VIVID_FEATURES_HUAWEI,
	    sizeof(VkPhysicalDeviceHdrVividFeaturesHUAWEI) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HDR_SMPTE_ST_209450_FEATURES_GOOGLE,
	    sizeof(VkPhysicalDeviceHdrSmpteSt209450FeaturesGOOGLE) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_ROBUSTNESS_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceVertexAttributeRobustnessFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLAMP_ZERO_ONE_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceDepthClampZeroOneFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_VECTOR_FEATURES_NV,
	    sizeof(VkPhysicalDeviceCooperativeVectorFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_VECTOR_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceCooperativeVectorFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TILE_SHADING_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceTileShadingFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_LAYERED_FEATURES_VALVE, sizeof(VkPhysicalDeviceFragmentDensityMapLayeredFeaturesVALVE) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_METERING_FEATURES_NV,
	    sizeof(VkPhysicalDevicePresentMeteringFeaturesNV) },
	{ VK_STRUCTURE_TYPE_EXTERNAL_COMPUTE_QUEUE_DEVICE_CREATE_INFO_NV,
	    sizeof(VkExternalComputeQueueDeviceCreateInfoNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_UNIFORM_BUFFER_UNSIZED_ARRAY_FEATURES_EXT, sizeof(VkPhysicalDeviceShaderUniformBufferUnsizedArrayFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_MIXED_FLOAT_DOT_PRODUCT_FEATURES_VALVE, sizeof(VkPhysicalDeviceShaderMixedFloatDotProductFeaturesVALVE) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVE_RESTART_INDEX_FEATURES_EXT,
	    sizeof(VkPhysicalDevicePrimitiveRestartIndexFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FORMAT_PACK_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceFormatPackFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_THROTTLE_HINT_FEATURES_SEC,
	    sizeof(VkPhysicalDeviceThrottleHintFeaturesSEC) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TENSOR_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceTensorFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_TENSOR_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceDescriptorBufferTensorFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT8_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderFloat8FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DATA_GRAPH_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceDataGraphFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CACHE_INCREMENTAL_MODE_FEATURES_SEC, sizeof(VkPhysicalDevicePipelineCacheIncrementalModeFeaturesSEC) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DATA_GRAPH_MODEL_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceDataGraphModelFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_UNTYPED_POINTERS_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderUntypedPointersFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_64_BIT_INDEXING_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShader64BitIndexingFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUEUE_PERF_HINT_FEATURES_QCOM,
	    sizeof(VkPhysicalDeviceQueuePerfHintFeaturesQCOM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PERFORMANCE_COUNTERS_BY_REGION_FEATURES_ARM, sizeof(VkPhysicalDevicePerformanceCountersByRegionFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COMPUTE_OCCUPANCY_PRIORITY_FEATURES_NV,
	    sizeof(VkPhysicalDeviceComputeOccupancyPriorityFeaturesNV) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_LONG_VECTOR_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderLongVectorFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TEXTURE_COMPRESSION_ASTC_3D_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceTextureCompressionASTC3DFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_PARTITIONED_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderSubgroupPartitionedFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SPLIT_BARRIER_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceShaderSplitBarrierFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceDescriptorHeapFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_INSTRUMENTATION_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceShaderInstrumentationFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_ADDRESS_COMMANDS_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceDeviceAddressCommandsFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ADDRESS_BINDING_UNRESTRICTED_FEATURES_EXT, sizeof(VkPhysicalDeviceVertexAddressBindingUnrestrictedFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_CONSTANT_DATA_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderConstantDataFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ABORT_FEATURES_KHR,
	    sizeof(VkPhysicalDeviceShaderAbortFeaturesKHR) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DATA_GRAPH_OPTICAL_FLOW_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceDataGraphOpticalFlowFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_TILING_CONTROL_FEATURES_EXT,
	    sizeof(VkPhysicalDeviceImageTilingControlFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_OCP_MICROSCALING_TYPES_FEATURES_EXT, sizeof(VkPhysicalDeviceShaderOCPMicroscalingTypesFeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_MAINTENANCE_1_FEATURES_EXT, sizeof(VkPhysicalDeviceCooperativeMatrixMaintenance1FeaturesEXT) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_ALLOCATION_ALIGNMENT_FEATURES_VALVE, sizeof(VkPhysicalDeviceBufferDeviceAddressAllocationAlignmentFeaturesVALVE) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_LAYOUTS_FEATURES_ARM,
	    sizeof(VkPhysicalDeviceCooperativeMatrixLayoutsFeaturesARM) },
	{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_DRM_SYNCOBJ_FEATURES_EXT, sizeof(VkPhysicalDeviceExternalSemaphoreDrmSyncobjFeaturesEXT) },
	{ 0, 0 }
};
