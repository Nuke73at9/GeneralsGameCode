set(WW3D2_SRC
    aabtree.cpp
    aabtree.h
    #aabtreebuilder.cpp
    #aabtreebuilder.h
    agg_def.cpp
    agg_def.h
    animatedsoundmgr.cpp
    animatedsoundmgr.h
    #animobj.cpp
    #animobj.h
    #assetmgr.cpp
    #assetmgr.h
    assetstatus.cpp
    assetstatus.h
    Backend/DX8Backend.cpp
    Backend/DX8Backend.h
    Backend/RenderBackend.h
    bitmaphandler.cpp
    bitmaphandler.h
    bmp2d.cpp
    bmp2d.h
    #boxrobj.cpp
    #boxrobj.h
    bwrender.cpp
    bwrender.h
    #camera.cpp
    #camera.h
    #classid.h # unused
    collect.cpp
    collect.h
    colorspace.h
    coltest.cpp
    coltest.h
    coltype.h
    composite.cpp
    composite.h
    #dazzle.cpp
    #dazzle.h
    #ddsfile.cpp
    #ddsfile.h
    #decalmsh.cpp
    #decalmsh.h
    decalsys.cpp
    decalsys.h
    distlod.cpp
    distlod.h
    dllist.h
    dx8caps.cpp
    dx8caps.h
    dx8fvf.cpp
    dx8fvf.h
    dx8indexbuffer.cpp
    dx8indexbuffer.h
    dx8list.h
    dx8polygonrenderer.cpp
    dx8polygonrenderer.h
    dx8renderer.cpp
    dx8renderer.h
    dx8rendererdebugger.cpp
    dx8rendererdebugger.h
    dx8texman.cpp
    dx8texman.h
    dx8vertexbuffer.cpp
    dx8vertexbuffer.h
    dx8webbrowser.cpp
    dx8webbrowser.h
    dx8wrapper.cpp
    dx8wrapper.h
    dynamesh.cpp
    dynamesh.h
    font3d.cpp
    font3d.h
    formconv.cpp
    formconv.h
    # GeneralsX @build fbraz 10/02/2026 BenderAI - FramGrab uses Windows-only VFW/AVI APIs (Phase 3 out-of-scope)
    #FramGrab.cpp
    #framgrab.h
    hanim.cpp
    hanim.h
    #hanimmgr.cpp
    #hanimmgr.h
    hcanim.cpp
    hcanim.h
    #hlod.cpp
    #hlod.h
    hmdldef.cpp
    hmdldef.h
    #hmorphanim.cpp
    #hmorphanim.h
    #hrawanim.cpp
    #hrawanim.h
    htree.cpp
    htree.h
    #htreemgr.cpp
    #htreemgr.h
    IRenderBackend.h
    intersec.cpp
    intersec.h
    intersec.inl
    inttest.h
    layer.cpp
    layer.h
    #light.cpp
    #light.h
    #lightenvironment.cpp
    #lightenvironment.h
    line3d.cpp
    line3d.h
    #linegrp.cpp
    #linegrp.h
    #mapper.cpp
    #mapper.h
    matinfo.cpp
    matinfo.h
    matpass.cpp
    matpass.h
    #matrixmapper.cpp
    #matrixmapper.h
    #mesh.cpp
    #mesh.h
    #meshbuild.cpp
    #meshbuild.h
    meshdam.cpp
    meshdam.h
    #meshgeometry.cpp
    #meshgeometry.h
    #meshmatdesc.cpp
    #meshmatdesc.h
    #meshmdl.cpp
    #meshmdl.h
    #meshmdlio.cpp
    metalmap.cpp
    metalmap.h
    missingtexture.cpp
    missingtexture.h
    #motchan.cpp
    #motchan.h
    #nullrobj.cpp
    #nullrobj.h
    #part_buf.cpp
    #part_buf.h
    #part_emt.cpp
    #part_emt.h
    #part_ldr.cpp
    #part_ldr.h
    pivot.cpp
    pivot.h
    pointgr.cpp
    pointgr.h
    polyinfo.cpp
    polyinfo.h
    predlod.cpp
    predlod.h
    prim_anim.cpp
    prim_anim.h
    projector.cpp
    projector.h
    proto.cpp
    proto.h
    proxy.h
    rddesc.h
    #render2d.cpp
    #render2d.h
    render2dsentence.cpp
    render2dsentence.h
    renderobjectrecycler.cpp
    renderobjectrecycler.h
    rendobj.cpp
    rendobj.h
    #rinfo.cpp
    #rinfo.h
    ringobj.cpp
    ringobj.h
    robjlist.h
    #scene.cpp
    #scene.h
    segline.cpp
    segline.h
    seglinerenderer.cpp
    seglinerenderer.h
    #shader.cpp
    #shader.h
    shattersystem.cpp
    shattersystem.h
    shdlib.h
    snappts.cpp
    snapPts.h
    sortingrenderer.cpp
    sortingrenderer.h
    soundlibrarybridge.h
    soundrobj.cpp
    soundrobj.h
    sphereobj.cpp
    sphereobj.h
    static_sort_list.cpp
    static_sort_list.h
    statistics.cpp
    statistics.h
    streak.cpp
    streak.h
    streakRender.cpp
    streakRender.h
    stripoptimizer.cpp
    stripoptimizer.h
    surfaceclass.cpp
    surfaceclass.h
    texproject.cpp
    texproject.h
    #textdraw.cpp # unused
    textdraw.h
    texture.cpp
    texture.h
    texturefilter.cpp
    texturefilter.h
    textureloader.cpp
    textureloader.h
    texturethumbnail.cpp
    texturethumbnail.h
    #vertmaterial.cpp
    #vertmaterial.h
    visrasterizer.cpp
    visrasterizer.h
    w3d_dep.cpp
    w3d_dep.h
    #w3d_file.h
    w3d_obsolete.h
    w3d_util.cpp
    w3d_util.h
    w3derr.h
    w3dexclusionlist.cpp
    w3dexclusionlist.h
    ww3d.cpp
    ww3d.h
    ww3dformat.cpp
    ww3dformat.h
    ww3dids.h
    ww3dtrig.h
)

# Tiberium Project @feature Direct3D 9 renderer: the Direct3D 8 adapter over Direct3D 9
if(SAGE_USE_D3D9)
    list(APPEND WW3D2_SRC
        d3d9compat/d3d8on9.cpp
        d3d9compat/d3d8on9.h
        damagelook.cpp
        damagelook.h
        postprocess.cpp
        postprocess.h
        sage2/sage2builtin.cpp
        sage2/sage2builtin.h
        sage2/sage2effect.cpp
        sage2/sage2effect.h
        sage2/sage2globals.cpp
        sage2/sage2globals.h
        sage2/sage2lighting.cpp
        sage2/sage2lighting.h
        sage2/sage2material.cpp
        sage2/sage2material.h
        sage2/sage2post.cpp
        sage2/sage2post.h
        sage2/sage2scene.cpp
        sage2/sage2scene.h
        sage2/sage2terrain.cpp
        sage2/sage2terrain.h
        sage2/sage2terrainatlas.cpp
        sage2/sage2terrainatlas.h
        sage2/sage2shadow.cpp
        sage2/sage2shadow.h
        sage2/sage2softparticle.cpp
        sage2/sage2softparticle.h
        sage2/sage2ssao.cpp
        sage2/sage2ssao.h
        sage2/sage2outline.cpp
        sage2/sage2outline.h
        sage2/sage2shroud.cpp
        sage2/sage2shroud.h
        shaders/shroud_overlay_ps.h
        sage2/sage2raytracing.cpp
        sage2/sage2raytracing.h
        shaders/rt/spv_rtao.h
        sage2/sage2topview.cpp
        sage2/sage2topview.h
        sage2/sage2road.cpp
        sage2/sage2road.h
        sage2/sage2water.cpp
        sage2/sage2water.h
        sage2/sage2texture.cpp
        sage2/sage2texture.h
        shaders/damagelook_ps.h
        shaders/postprocess_blur_ps.h
        shaders/postprocess_bright_ps.h
        shaders/postprocess_combine_ps.h
        shaders/postprocess_vs.h
        shaders/sage2object_ps.h
        shaders/sage2object_vs.h
        shaders/fxaa_ps.h
        shaders/softparticle_ps.h
        shaders/softparticle_vs.h
    )
endif()

if(WIN32)
    list(APPEND WW3D2_SRC
        FramGrab.cpp
        framgrab.h
    )
endif()

add_library(corei_ww3d2 INTERFACE)

target_sources(corei_ww3d2 INTERFACE ${WW3D2_SRC})

# GeneralsX @build fbraz 11/02/2026 BenderAI - Enable FreeType text rendering on Linux/macOS
target_compile_definitions(corei_ww3d2 INTERFACE
    $<$<PLATFORM_ID:Linux,Darwin>:SAGE_USE_FREETYPE>
)

target_include_directories(corei_ww3d2 INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

if (MSVC AND NOT IS_VS6_BUILD)
    target_link_libraries(corei_ww3d2 INTERFACE
        comsuppw
    )
endif()

# GeneralsX @build fbraz 11/02/2026 BenderAI - FreeType2 for Unix text rendering (Linux + macOS Phase 5)
if(UNIX)
    find_package(Freetype REQUIRED)
    # GeneralsX @build felipebraz 20/06/2025 fontconfig needed on macOS too (render2dsentence.cpp uses Locate_Font_FontConfig)
    find_package(Fontconfig REQUIRED)
    # GeneralsX @build felipebraz 24/02/2026 fontconfig static lib (vcpkg) links iconv; must be explicit on macOS
    find_package(Iconv REQUIRED)
endif()

# Tiberium Project @feature ray-traced passes on DXVK's Vulkan device, through the render-device
# interface (Core/Libraries/Source/RHI); without it the passes are left out and nothing changes
if(SAGE_USE_D3D9 AND SAGE_USE_VULKAN_RHI)
    target_link_libraries(corei_ww3d2 INTERFACE core_rhi)
    target_compile_definitions(corei_ww3d2 INTERFACE RTS_RHI_VULKAN=1)
endif()

target_link_libraries(corei_ww3d2 INTERFACE
    core_browserengine
    core_wwlib
    core_wwmath
    corei_platform
    $<$<PLATFORM_ID:Linux>:Freetype::Freetype>
    $<$<PLATFORM_ID:Darwin>:Freetype::Freetype>
    $<$<PLATFORM_ID:Linux>:Fontconfig::Fontconfig>
    $<$<PLATFORM_ID:Darwin>:Fontconfig::Fontconfig>
    $<$<PLATFORM_ID:Darwin>:Iconv::Iconv>
)
