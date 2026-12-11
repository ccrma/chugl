# Changes

## 0.3.2 (alpha)
- bugfixes:
  - fixed segfault in GLines.positions(vec2[], int). Thanks Ben for reporting
- Chudata: persistent storage (e.g. for game saves). Works with WebChuGL too via IndexedDB  API (thanks Ben)
- added `GWindow.url(string)` to open a url in the default browser. implemented for windows, macos, web.
  - if someone wants to help with linux, lmk!
- new examples
  - rendergraph/hud.ck
  - rendergraph/rendertexture.ck

## 0.3.1 (alpha)
- major garbage collection improvements for many components including GMesh, Geometry, Material, Shaders, etc.
  - thanks Alex Han for reporting the memory leak
  - `GGen.detachSubgraph()` disconnects the entire subgraph under the given GGen. Helpful for freeing / GCing an entire subgraph of scene components.
- add component finding methods to `GGen` (thanks Niccolo!)
  - `GGen@ findParent(Type type);`
  - `GGen[] findParents(Type type);`
  - `GGen@ findChild(Type type, int recurse);`
  - `GGen[] findChildren(Type type, int recurse);`
  - `int isa(Type type);`
- add builtin textures (useful for material defaults)
  - `Texture.whitePixel()`
  - `Texture.blackPixel()`
  - `Texture.magentaPixel()`
  - `Texture.normalPixel()`
- Screen shaders are now now automatically given the correct vertex layout when applied to a `ScreenPass`
- add `UI.getStyle().scaleAllSizes(float scale)` to increase imgui window scale
- add `UI_IO` imgui class
- add `Material.removeUniform(int location)`
- add `ChuGL_Stats` and `GG.stats()`
- bugfixes:
  - potential segfault in `PolygonGeometry`
  - segfault in `GMesh(Geometry, Material)` constructor
- new example: `deep/tetris.ck`

## 0.3.0 (alpha)
- add `TextureLoadDesc.srgb` for loading image data into srgb textures
- Add YCrCb video decoding mode to `Video`
- Updated cmake to build on linux. (thanks Lejun)
- add new operator overloads `GGen[] --> GGen` and `GGen[] --< GGen` for grucking / ungrucking arrays of GGens all at once (thanks Brendan)
- add `Color.srgb(vec3)` and `Color.linear(vec3)` for converting between linear and srgb color spaces
- add `PhongMaterial.uvOffset()` and `PhongMaterial.uvScale()` for repeating/scrolling textures
- `Webcam` now has linux support! 
- add `int GWindow.minimized()` to detect if the window is currently minimized (thanks to Nick for the misunderstanding)
- Examples
  - `deep/video-ycrcb.ck`: demonstrating the YCrCb decoding mode on `Video` UGen
  - `deep/skybox-shader.ck`: procedural sky rendering via custom skybox shader
- Bug fixes
  - fixed bug of FlatMaterial.emissive not being properly set
  - fixed crash caused by using a Material with no Shader
  - fixed bug where main camera (`GG.camera()`) was being incorrectly replaced upon instantiating a new `GScene` 
  - fixed segfault caused by setting a null texture to `Material.texture(int, Texture)`
  - `GGen.detach()` and `GGen.detachChildren()` now correctly set the `.parent()` pointers of all detached children to null.
  - `GVideo.rate()` now properly returns a float
  - fix segfault caused by GText on Linux
  - fix rare race condition on startup caused by the graphics thread broadcasting WindowResizeEvent
  - fix segfault caused by walking scenegraph and calling `update(float dt)` during GG.autoUpdate()
- General improvements:
  - add warning when setting RenderPass.clear(false) on a GScene that has a skybox
  - setting `FlatMaterial.color()` and `PhongMaterial.color()` no longer override the alpha value to be 1
  - improved performance of default skybox material shader
  - Material uniform updates are now batch-written to the GPU, improving renderer performance

## 0.2.9 (alpha)
- Bug fixes
  - fixed transparency depth sorting when using an orthographic camera. the original math was so scuffed (thanks Ben)
  - fix crash caused by changing material of GGee primitives, see https://github.com/ccrma/chugl/issues/8 (thanks Nathan)
  - calling Material.storageBuffer(...) with an empty chuck array no longer crashes
  - fix GWindow.sizeLimits(...) to allow non-integer aspect ratios, e.g. 1.6:1
- New Examples
  - deep/meshlines.ck: 3D line rendering that supports per-vertex line width, dashed lines, and more

## 0.2.8 (alpha)
- Gamepad support! (see basic/gamepad.ck)
- Material blend modes! Additive, multiplicative, subtractive, custom, etc. (see basic/blend.ck)
- GCamera `.aspect()` and `.autoUpdateAspect()`
- Add `TextureLoadDesc.read` to read the texture data into a chuck array on load
- `UI_DrawList` methods that ended in `...Ex` were renamed to take advantage of method overloading, e.g. `.addLineEx(...)` renamed to `.addLine()`
  - plus general improvements to `UI_DrawList` and `UI_DrawFlags` docs
- Add `GWindow.snooze()` which puts the graphics window in a low-power mode that only refreshes upon receiving user input. Useful for editing tools / static apps
- New Examples
  - basic/gamepad.ck
  - basic/blend.ck
  - deep/lines3d.ck
  - deep/custom-material.ck
  - rendergraph/shadertoy.ck
- Bug fixes
  - camera raycast methods (e.g. `NDCToWorldPos`) fixed when using a render-target that is *not* the same resolution as the GWindow (basically we assumed camera aspect was always same as GWindow aspect when in reality it is determined by color target its rendering too)
  - fix Texture.load() bug where some textures were incorrectly loaded with negative dimensions.
  - fixed `GWindow.sizeLimits()` not correctly updating window size (thanks Ben)

## 0.2.7 (alpha)
- add `GModel` for loading 3D asset models (currently supports OBJ)
- add `GPolyhedron` and `PolyhedronGeometry` for builtin platonic solids
- add `GG.bloom()` and `GG.bloomPass()` to streamline adding bloom to the default scene
- add `GWindow.files()` to detect draggin+dropping files onto the screen (see basic/gwindow.ck example!)
- add `Material.wireframe(int)` to easily toggle whether a mesh is rendered as a wireframe
- add `Texture.save(string)` to save a GPU texture to a .png
- add `Geometry.indexCount()` to control the number of indices drawn in an indexed draw
- new `GText` features
  - `GText.characters(int)` to control the number of characters rendered on a GText
  - `GText.width(int)` to set text wrap width
  - `GText.align(int)` to set left/center/right alignment
  - `GText.size(int)` to scale text size while respecting wrap and alignment
- new examples:
  - basic/gmodel.ck
  - basic/gtext.ck (added new GText features)
  - basic/gwindow.ck (added new GWindow features)
  - basic/ggen_primitives.ck (see new GPolyhedron)
  - basic/geo_and_mat.ck (see new PolyhedronGeometry)
- bugfixes: 
  - incorrect transparency sorting on scenes with a large number of materials
  - scene background color not affecting clearcolor, causing semi-transparent objects (e.g. GText) to render incorrectly

## 0.2.6 (alpha)

- NEW: Transparency!! (alpha-blended and sorted back to front). See examples/basic/transparency.ck
- NEW: Shadow Mapping (a basic first version)
  - Implemented shadow mapping for GDirLight and GSpotLight (GPointLight currently not supported)
  - See examples/deep/shadows.ck
- Reworked render graph API
  - `RenderPass` is now the base class of `ScenePass` (which renderas a GScene to a target texture, formerly this was called `RenderPass`) and `ScreenPass` (which renders a full-screen quad, useful for post processing effects)
  - Added new `RenderPass` methods `.clear()`, `.scissor()`, `.scissorNormalized()`, `.viewport()` and `.viewportNormalized()` 
  - Added `ScenePass.msaa(int)` which can be used to toggle MSAA antialiasing
  - Add resolution, time, delta_time, frame_count, mouse state, and chuck VM sample rate info to shader #FRAME_UNIFORMS. Simplifies writing generative shaders in shadertoy-style.
- UI improvements:
  - Add `UI.knob(...)` widgets
  - Add `UI.image(...)` and `UI.imageButton(...)` methods, which allow adding ChuGL Textures to UI. 
- Textures
  - Changed `TextureDesc.mips()` semantics. Set to `true` to generate a full mip chain, set to `false` to not create any mips beyond level 0.
  - Add `TextureDesc.resizable`, `TextureDesc.widthRatio` and `TextureDesc.heightRatio` to create resizable textures, i.e. textures that change in dimensions relative to window resolution. (helpful to make your app robust against changing screen sizes)
  - Add `Texture.write(int ptr)` which copies data from a pointer from a separate ChuGin. Use with caution!
  - change default surface texture to be non-srgb, add `OutputPass.gamma()` to control whether or not to apply gamma correction.
    - this simplifies getting accurate colors in basic 2D scenes without complex lighting. Before, all colors would get rendered into an srgb buffer meaning the user would have to manually convert them into *linear* space in their code. Now a simple `ScenePass` that outputs directly to the graphics window will preserve color values. For more details, read [this](https://medium.com/@tomforsyth/the-srgb-learning-curve-773b7f68cf7a).
- Bug fixes
  - fix `GGen.lookAt(vec3 pos)` bug when up vector and forward vectors were collinear. Added `GGen.lookAt(vec3 pos, vec3 up)` which takes a custom up vector.
  - fix `GText.defaultFont()` not setting custom font path correctly
  - fix segfault caused by sending large amount of data to `UI.plotLines()`
  - setting `TextureLoadDesc.gen_mips` to false no longer erroneously generates a mip chain
  - fix `UI.beginChild(...)` not properly returning a value
  - Add normal matrix to #DRAW_UNIFORMS shader include to enable correct calculations of normal vectors for Meshes with non-uniform scale
- GText: Add antialias method `GText.antialias()`
- New Examples
  - basic/transparency.ck
    - how to use transparent materials
  - rendergraph/slime.ck
    - slime mold simulation using compute passes!
  - deep/pokemon_cries.ck
    - Gameboy APU emulator that synthesis all Gen I pokemon cries!
  - deep/shadows.ck
    - shadowmapping for directional and spot lights!
- Under the Hood
  - Large architecture refactor to use a rendergraph + gpu resource cache + sorted drawcall structs to organize and dispatch GPU commands.
    - Inspired by [this blog](https://blog.mecheye.net/2023/09/how-to-write-a-renderer-for-modern-apis/) and the [noclip.website renderer](https://github.com/magcius/gfxrlz)
    - Caching GPU resources (namely BindGroups and TextureViews) significantly improves performance and increases the maximum number of draw calls that can be issued each frame
