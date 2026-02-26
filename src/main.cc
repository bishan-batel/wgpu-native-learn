#include <cpptrace/basic.hpp>
#include <crab/preamble.hpp>
#include <csignal>
#include <cstddef>
#include <fmt/base.h>
#include <fmt/ostream.h>
#include <fstream>
#include <webgpu/webgpu.h>
#include <webgpu/webgpu.hpp>
#include <webgpu/webgpu-raii.hpp>
#include <GLFW/glfw3.h>
#include <glfw3webgpu.h>
#include <spdlog/spdlog.h>

extern "C" void signal_handler(int) {
  // cpptrace::get_safe_object_frame(frame_ptr address, safe_object_frame *out)
  cpptrace::generate_trace().print_with_snippets();
  std::exit(1);
}

class Application final {
public:

  auto init() -> void {
    std::signal(SIGSEGV, &signal_handler);

    spdlog::set_pattern("[%^%l%$] %v");

    crab_check(glfwInit(), "Failed to initialize GLFW: {}", []() {
      const char* description;
      int code = glfwGetError(&description);
      return fmt::format("Code {} - {}", code, description);
    }());

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    // contruct window
    window = glfwCreateWindow(1000, 1000, "Learn WGPU", nullptr, nullptr);

    wgpu::raii::Instance instance = wgpu::createInstance();

    spdlog::info("Creating GLFW Window Surface");
    surface = {glfwCreateWindowWGPUSurface(*instance, window)};
    crab_check(surface, "Failed to create surface");

    spdlog::info("Requesting Adapter");
    wgpu::RequestAdapterOptions adapter_options{};
    adapter_options.setDefault();
    adapter_options.compatibleSurface = *surface;
    wgpu::raii::Adapter adapter = instance->requestAdapter(adapter_options);
    crab_check(adapter, "Failed to get WGPU Adapter");

    {
      spdlog::info("Requesting Device");
      wgpu::DeviceDescriptor device_descriptor{};
      device_descriptor.setDefault();
      device_descriptor.label = wgpu::StringView{"NA-Device"};
      device_descriptor.requiredFeatureCount = 0;
      device_descriptor.requiredLimits = nullptr;
      device_descriptor.defaultQueue.nextInChain = nullptr;
      device_descriptor.defaultQueue.label = wgpu::StringView{"Default Command Queue"};

      device_descriptor.deviceLostCallbackInfo = WGPUDeviceLostCallbackInfo{
        .nextInChain = nullptr,
        .mode = WGPUCallbackMode_AllowProcessEvents,
        .callback =
          [](WGPUDeviceImpl* const*, WGPUDeviceLostReason, WGPUStringView wreason, void*, void*) {
            wgpu::StringView reason = wreason;

            spdlog::info("Device Lost, Reason: {}", reason.data);
            std::cout << std::endl;
          },
        .userdata1 = nullptr,
        .userdata2 = nullptr,
      };

      device_descriptor.uncapturedErrorCallbackInfo.callback = {
        [](WGPUDeviceImpl* const*, WGPUErrorType error, WGPUStringView reason, void*, void*) {
          spdlog::error("WGPUERROR {}: Reason: {}", std::to_underlying(error), reason.data);
        },
      };

      device = adapter->requestDevice(device_descriptor);
      crab_check(device, "Failed to get device");
    }

    {

      spdlog::info("Requesting Device Queue");
      queue = device->getQueue();
      crab_check(queue, "Failed to get WGPU queue from device");

      wgpu::QueueWorkDoneCallbackInfo work_done{};
      work_done.setDefault();
      work_done.mode = WGPUCallbackMode_AllowProcessEvents,
      work_done.callback = [](WGPUQueueWorkDoneStatus status, void*, void*) {
        spdlog::trace("QueueWorkDoneCallback - ", std::to_underlying(status));
      };
      queue->onSubmittedWorkDone(work_done);
    }

    spdlog::info("Configuring surface for swapchain");

    wgpu::SurfaceConfiguration config = {};

    // Configuration of the textures created for the underlying swap chain
    config.width = 1000;
    config.height = 1000;
    config.usage = wgpu::TextureUsage::RenderAttachment;

    wgpu::SurfaceCapabilities surface_capabilities{};
    surface_capabilities.setDefault();

    surface->getCapabilities(*adapter, &surface_capabilities);
    crab_check(surface_capabilities.formatCount != 0, "Surface does not support any texture formats");
    surface_format = surface_capabilities.formats[0];
    config.format = surface_format;

    // And we do not need any particular view format:
    config.viewFormatCount = 0;
    config.viewFormats = nullptr;
    config.device = *device;
    config.presentMode = wgpu::PresentMode::Fifo;
    config.alphaMode = wgpu::CompositeAlphaMode::Auto;

    surface->configure(config);

    init_render_pipeline();
    spdlog::info("Finished Initialization");
  }

  auto init_render_pipeline() -> void {
    spdlog::info("Creating Shader");

    const String shader_source = (StringStream{} << std::ifstream{"shaders/triangle.wgsl"}.rdbuf()).str();
    // spdlog::info("Read in shader: {:?}", shader_source);

    {
      wgpu::ShaderModuleDescriptor shader_desc;
      shader_desc.label = wgpu::StringView{"Triangle Shader"};
#ifdef WEBGPU_BACKEND_WGPU
      shader_desc.hintCount = 0;
      shader_desc.hints = nullptr;
#endif
      wgpu::ShaderSourceWGSL code_source;
      code_source.chain.next = nullptr;
      code_source.chain.sType = wgpu::SType::ShaderSourceWGSL;
      code_source.code = wgpu::StringView{shader_source};
      // code_source.code =
      // Connect the chain

      WGPUShaderSourceWGSL* chain_ptr = &code_source;
      shader_desc.nextInChain = static_cast<WGPUChainedStruct*>(reinterpret_cast<WGPUChainedStruct*>(chain_ptr));

      module = device->createShaderModule(shader_desc);
    }

    spdlog::info("Creating Render Pipeline");

    wgpu::RenderPipelineDescriptor pipeline_desc{};
    pipeline_desc.setDefault();

    // Vertex State
    {
      pipeline_desc.vertex.bufferCount = 0;
      pipeline_desc.vertex.buffers = nullptr;

      pipeline_desc.vertex.module = *module;
      pipeline_desc.vertex.entryPoint = wgpu::StringView{"vs_main"};
      pipeline_desc.vertex.constantCount = 0;
      pipeline_desc.vertex.constants = nullptr;
    }

    // Primitive Options
    {
      wgpu::PrimitiveState state;
      state.setDefault();
      state.cullMode = wgpu::CullMode::None;
      state.frontFace = wgpu::FrontFace::CCW;
      state.stripIndexFormat = wgpu::IndexFormat::Undefined;
      pipeline_desc.primitive = state;
    }

    wgpu::FragmentState fragment_state;
    {
      fragment_state.setDefault();
      fragment_state.module = *module;
      fragment_state.entryPoint = wgpu::StringView{"fs_main"};
      fragment_state.constantCount = 0;
      fragment_state.constants = nullptr;
      pipeline_desc.fragment = &fragment_state;
    }

    pipeline_desc.depthStencil = nullptr;

    // Blending

    wgpu::BlendState blend_state;
    wgpu::ColorTargetState color_target;

    {
      color_target.format = surface_format;
      color_target.blend = &blend_state;
      color_target.writeMask = wgpu::ColorWriteMask::All;
      blend_state.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
      blend_state.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
      blend_state.color.operation = wgpu::BlendOperation::Add;
    }

    // We have only one target because our render pass has only one output color
    // attachment.
    fragment_state.targetCount = 1;
    fragment_state.targets = &color_target;

    // Samples per pixel
    pipeline_desc.multisample.count = 1;
    // Default value for the mask, meaning "all bits on"
    pipeline_desc.multisample.mask = ~0u;
    // Default value as well (irrelevant for count = 1 anyways)
    pipeline_desc.multisample.alphaToCoverageEnabled = false;

    // no data layout
    pipeline_desc.layout = nullptr;

    pipeline = device->createRenderPipeline(pipeline_desc);
    crab_check(pipeline, "Failed to create render pipeline");
  }

  auto render(const wgpu::TextureView& target_view) -> void {

    wgpu::CommandEncoderDescriptor encoder_desc = {};
    encoder_desc.setDefault();
    encoder_desc.label = wgpu::StringView{"Main Command Encoder"};

    wgpu::raii::CommandEncoder encoder = device->createCommandEncoder(encoder_desc);

    // Create the render pass that clears the screen with our color
    wgpu::RenderPassDescriptor render_pass_desc{};
    render_pass_desc.setDefault();

    // The attachment part of the render pass descriptor describes the target texture of the pass
    wgpu::RenderPassColorAttachment render_pass_color_attachment;
    render_pass_color_attachment.setDefault();
    render_pass_color_attachment.view = target_view;
    render_pass_color_attachment.resolveTarget = nullptr;
    render_pass_color_attachment.loadOp = wgpu::LoadOp::Clear;
    render_pass_color_attachment.storeOp = wgpu::StoreOp::Store;
    render_pass_color_attachment.clearValue = wgpu::Color{0.9, 0.1, 0.2, 1.0};

#ifndef WEBGPU_BACKEND_WGPU
    render_pass_color_attachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
#endif

    render_pass_desc.colorAttachmentCount = 1;
    render_pass_desc.colorAttachments = &render_pass_color_attachment;
    render_pass_desc.depthStencilAttachment = nullptr;
    render_pass_desc.timestampWrites = nullptr;

    // Main Render Pass
    {
      wgpu::raii::RenderPassEncoder render_pass = encoder->beginRenderPass(render_pass_desc);
      render_pass->setPipeline(*pipeline);
      render_pass->draw(3u, 1u, 0u, 0u);
      render_pass->end();
    }

    // Finally encode and submit the render pass
    wgpu::CommandBufferDescriptor command_buffer_descr = {};
    command_buffer_descr.label = wgpu::StringView{"Command buffer"};

    wgpu::raii::CommandBuffer command = encoder->finish(command_buffer_descr);

    // free encoder
    // encoder->release();

    spdlog::trace("Submitting command");

    queue->submit(1, &*command);

    spdlog::trace("Command submitted");
  }

  auto update() -> void {
    glfwPollEvents();

    wgpu::raii::TextureView target_view = get_next_surface_texture_view();

    if (not target_view) {
      return;
    }

    render(*target_view);

    // present surface
    surface->present();

    // tick or poll the device dependning on backend
#if defined(WEBGPU_BACKEND_DAWN)
    device->tick();
#elif defined(WEBGPU_BACKEND_WGPU)
    device->poll(false, nullptr);
#endif
  }

  auto shutdown() -> void {
    spdlog::info("Shutting Down");
    surface->unconfigure();
    surface->release();
    glfwTerminate();
  }

  [[nodiscard]] auto is_running() const -> bool {
    return not glfwWindowShouldClose(window);
  }

  [[nodiscard]] auto get_next_surface_texture_view() -> wgpu::raii::TextureView {
    // Get the surface texture
    wgpu::SurfaceTexture surfaceTexture;

    surface->getCurrentTexture(&surfaceTexture);

    if (surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal) {
      spdlog::warn("Getting the surface texture returned status of: {}", std::to_underlying(surfaceTexture.status));
      return {};
    }

    wgpu::Texture texture{surfaceTexture.texture};

    // Create a view for this surface texture
    wgpu::TextureViewDescriptor viewDescriptor;
    viewDescriptor.label = wgpu::StringView{"Surface texture view"};
    viewDescriptor.format = texture.getFormat();
    viewDescriptor.dimension = wgpu::TextureViewDimension::_2D;
    viewDescriptor.baseMipLevel = 0;
    viewDescriptor.mipLevelCount = 1;
    viewDescriptor.baseArrayLayer = 0;
    viewDescriptor.arrayLayerCount = 1;
    viewDescriptor.aspect = wgpu::TextureAspect::All;
    wgpu::raii::TextureView texture_view = texture.createView(viewDescriptor);

#ifndef WEBGPU_BACKEND_WGPU
    // We no longer need the texture, only its view
    // (NB: with wgpu-native, surface textures must not be manually released)
    wgpuTextureRelease(surfaceTexture.texture);
#endif // WEBGPU_BACKEND_WGPU

    return texture_view;
  }

private:

  GLFWwindow* window{};
  wgpu::raii::Device device{};
  wgpu::raii::Queue queue{};
  wgpu::raii::Surface surface{};
  wgpu::raii::RenderPipeline pipeline{};
  wgpu::UncapturedErrorCallback uncaptured_error_callback{};
  wgpu::TextureFormat surface_format;
  wgpu::raii::ShaderModule module;
};

i32 main() {
  Application app;

  app.init();

  while (app.is_running()) {
    app.update();
  }

  app.shutdown();

  return 0;
}
