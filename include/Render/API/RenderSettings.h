#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <glm/glm.hpp>

/// @file RenderSettings.h
/// @brief Runtime-tunable rendering configuration. Changing the resolution or AA mode rebuilds the
///        renderer's offscreen targets on the fly; the rest of the engine is unaffected.

enum class AntiAliasing {
    None,   ///< straight to a single-sample target
    MSAA,   ///< hardware multisample + resolve, using msaaSamples
    FXAA,   ///< single-sample render + a post-process edge filter in the present pass
    TAA,    ///< single-sample, jittered, blended with the view's history through motion vectors
    SSAA,   ///< supersampling: the 3D drawn ssaaFactor times larger on each axis, then filtered down to the view's size
};

/// How the deferred path computes ambient occlusion (RenderSettings::aoMethod).
enum class AoMethod {
    SSAO,   ///< normal-oriented hemisphere samples; the cheap choice
    GTAO,   ///< ground-truth AO: horizon search per slice, accumulated over frames with the motion vectors
};

/// Where voxel GI's voxels come from (render.voxelSource): every mesh voxelised while the game runs, or the loaded
/// scenes' voxel bakes (precomputed voxels) with only what isn't baked voxelised on top.
enum class VoxelSource { Dynamic, Static };

/// The spatial filter of the screen-space denoiser (RenderSettings::ssrFilter), after its temporal accumulation.
enum class DenoiseFilter {
    Bilateral,       ///< 8 edge-aware taps: the cheapest
    ATrous,          ///< SVGF's wavelet, 1-5 passes guided by the per-pixel variance
    NonLocalMeans,   ///< patch similarity over a 7x7 window, variance-normalised (compute shaders; else ATrous)
    Blur,            ///< dual Kawase down / upsample chain, depth-aware, mixed in by roughness: wide and cheap
    Hybrid,          ///< two a-trous passes for detail, then the blur where noise remains
    Gaussian,        ///< separable 9-tap Gaussian (LearnOpenGL), 1-5 pass pairs, depth-aware: the simplest
};

/// How bloom blurs the bright image (RenderSettings::bloomMethod).
enum class BloomMethod {
    DualKawase,   ///< half-size levels down and back up, every level added: a sharp core and a wide tail, cheap
    Gaussian,     ///< a separable 9-tap Gaussian ping-ponged at half resolution (LearnOpenGL's bloom)
};

/// Which pipeline shades opaque lit geometry. Everything else in the frame — the shadow maps, the skybox,
/// sprites, transparency, gizmos, the selection outline, the present pass — is identical either way; only
/// this one stage differs, and both use the same Cook-Torrance BRDF (pbr_lighting.glsl), so the two should
/// render the same image.
///
/// @warning Deferred forces a SINGLE-SAMPLE scene target whatever `aa` says: its G-buffer shares the scene's
///          depth attachment, and a multisample renderbuffer cannot be attached alongside single-sample
///          colour textures. Use FXAA with it.
enum class RenderPath {
    Forward,    ///< one instanced PBR draw per (model, environment) batch. MSAA-capable. The default.
    Deferred,   ///< G-buffer geometry pass + one fullscreen shading pass. Single-sample only, ~83 MB at 1080p.
};

/// What a Light component's intensity means (RenderSettings::lightUnits). Legacy lights are unaffected: their values
/// stay plain multipliers in either mode.
enum class LightUnits {
    Artistic = 0,   ///< intensity is a multiplier; render.exposure scales the image
    Physical = 1,   ///< lumens (point, spot), lux (directional); the camera exposes in EV100
};

/// HDR-to-LDR operator applied in the present pass, mapping unbounded radiance into [0,1] before the gamma
/// encode so bright speculars and emissives no longer hard-clip. It applies to the 3D world, not to sprites or
/// text (RenderSettings::postProcess2D).
///
/// @warning The integer values are uploaded straight to the present shaders' `tonemap` uniform — keep them in
///          sync with the GLSL branches.
enum class TonemapMode {
    None     = 0,   ///< straight clamp
    Reinhard = 1,   ///< x / (1+x); simple, slightly desaturated highlights
    ACES     = 2,   ///< Narkowicz ACES filmic approximation
};

/// How sprite and material textures are sampled (RenderSettings::textureFilter). Render targets, shadow
/// maps, the IBL cubes and the text atlases keep their own filtering.
enum class TextureFilter {
    Nearest     = 0,   ///< blocky texels, no mipmaps: pixel art
    Linear      = 1,   ///< smooth, no mipmaps: shimmers when shrunk
    Bilinear    = 2,   ///< smooth, nearest mip level: visible seams where the level changes
    Trilinear   = 3,   ///< smooth, blended mip levels. The default
    Anisotropic = 4,   ///< trilinear, sharp at grazing angles (RenderSettings::anisotropy samples)
};

/// Environment cubemap, in OpenGL cube-face order: +X, -X, +Y, -Y, +Z, -Z. Absent or empty disables it.
///
/// This is the ENGINE-DEFAULT environment. A scene's own "environment" block overrides it per scene
/// (Scene::SceneEnvironment), and an individual mesh can override that again with its own "cubemap".
struct SkyboxSettings {
    bool                          enabled = false;
    bool                          drawBackground = true;   // false = hide the background cube but keep IBL
    float                         diffuse  = 1.0f;         // IBL irradiance (env-as-light) multiplier
    float                         specular = 1.0f;         // IBL reflection multiplier
    std::array<std::string, 6>    faces{};
};

struct RenderSettings {
    int          renderWidth  = 1920;             // internal/offscreen render resolution
    int          renderHeight = 1080;             // (independent of the window size)
    RenderPath   renderPath   = RenderPath::Forward;   // Forward | Deferred; see RenderPath above
    AntiAliasing aa           = AntiAliasing::MSAA;
    int          msaaSamples  = 2;                // only used when aa == MSAA (2, 4, 8, ...)
    bool         debugColliders = false;          // draw collider/hurtbox wireframes (initial state; toggled at runtime)
    // Editor light gizmos: a wireframe per light showing its reach and shape — a sphere at a point light's
    // falloff radius, a cone at a spot's outer angle, a sun and arrow for the directional. Drawn from the
    // lights' own parameters, so they read as a measurement rather than an icon. Editor only.
    bool         lightGizmos    = true;
    // Editor bone overlay: the selected object's skeleton drawn through its mesh (bones, joints, the physics
    // shapes of tagged bones), and click-to-select a bone. Editor only.
    bool         boneGizmos     = true;
    // Flat ambient fill added to lit shading in EDIT MODE ONLY, so an unlit or badly-lit scene stays visible
    // while authoring. Play never sees it either way. Turn it off to judge the real lighting without leaving
    // Edit mode — a scene that goes black with it off is a scene that will ship black.
    //
    // editorAmbientColor is the fill the editor supplies. A scene whose environment block authors its own
    // `ambient` overrides it, so per-scene art direction still wins; most scenes author none and get this.
    bool         editorAmbient      = true;
    glm::vec3    editorAmbientColor = glm::vec3(0.10f);
    bool         faceCulling  = false;            // Skips the backs of triangles, except on doubleSided materials. Off by default
    float        gamma        = 2.2f;             // output gamma exponent (sRGB ~2.2), applied in the shaders
    glm::vec3    sunDirection = glm::vec3(0.4f, 1.0f, 0.6f);   // from the ground towards the sun, any length
    float        ambient      = 0.35f;            // light in the shade, 0 to 1
    TonemapMode  tonemap      = TonemapMode::ACES; // HDR->LDR operator before the gamma encode
    float        exposure     = 1.0f;             // linear exposure multiplier applied before tonemapping
    // Selection outline for 3D meshes. true = screen-space mask dilate (outline.vs/.fs) — uniform ring width
    // and correct with several objects selected. false = the object-space stencil grow in drawOutline(), which
    // is cheaper but rings off-centre meshes unevenly. Sprites are unaffected either way.
    bool         outlinePost      = true;
    float        outlineThickness = 3.0f;         // ring width in pixels, screen-space path only
    // Directional shadow map. One cascade-less depth map for the scene's dirLight; point and spot lights are
    // unshadowed. Off skips the depth pass entirely and makes pbr_lighting.glsl return early, so it costs nothing.
    bool         shadows          = true;
    // Skip shadow-map work that cannot affect the picture: lights whose reach never touches the view, and
    // casters outside the light's own frustum. Every shadow pass otherwise redraws the WHOLE scene, which is
    // the dominant cost in a large one — and the cost that decides whether more shadowed lights are
    // affordable at all.
    //
    // Conservative by construction: a model with no CPU geometry to bound is never culled, and the tests
    // round towards "draw it". Off is the escape hatch if a shadow ever goes missing — turning it off should
    // change the picture in NO other way, which also makes it the A/B for measuring what it saves.
    bool         shadowCulling   = true;
    int          shadowMapSize    = 2048;         // square depth texture; changing it rebuilds the target
    // The shadow map covers a box `shadowExtent` world units on a side, centred ahead of the camera and
    // followed every frame. Bigger = more of the scene casts and receives, but each texel covers more world
    // (blockier shadows). shadowDistance is how far back along the light the ortho eye sits — it must clear
    // the tallest caster, or geometry gets clipped out of the map and stops casting.
    float        shadowDistance   = 60.0f;
    float        shadowExtent     = 40.0f;
    // Acne vs peter-panning. Raise these if surfaces self-shadow into stripes; lower them if shadows detach
    // from the objects casting them. shadowNormalBias is slope-scaled (applies to grazing angles).
    float        shadowBias       = 0.0015f;
    float        shadowNormalBias = 0.0035f;
    int          shadowPcf        = 1;            // sun PCF radius in texels: 4 + 4 * radius taps; 0 = one filtered tap
    // Point-light shadows: ONE depth cube map for the first point light flagged castShadow. Six depth passes
    // over the casters per frame (one per cube face), so this is the most expensive shadow the engine casts.
    bool         pointShadows     = true;
    // How many point lights may cast a shadow at once — the number of cube slices allocated, not a per-light
    // switch (that is `castShadow` on the component). Every point light the active path can LIGHT is allowed
    // to cast; this caps how many are paid for.
    //
    // It is a budget because point shadows are the most expensive kind by a wide margin: each casting light
    // is SIX depth passes and six faces of storage. At 512 per face that is ~6 MB and six scene walks per
    // light. Four is a deliberate middle: raise it for a lamp-lit interior, drop it to 1 for a sunlit
    // exterior where the point lights are decoration.
    int          pointShadowLights = 4;
    int          pointShadowSize  = 512;          // per cube FACE; the cube is six of these
    float        pointShadowBias  = 0.05f;        // WORLD units — the cube stores radial distance, not depth
    // Spot-light shadows: up to four, as tiles of one 2x2 atlas. One depth pass each.
    bool         spotShadows      = true;
    // How many spot lights may cast at once — layers allocated in the spot shadow array, clamped to what the
    // active path can light (4 forward, 8 deferred). The default is at that ceiling, so by default every lit
    // spot casts; lower it to buy back depth passes on a scene where the cones are decoration.
    //
    // A spot is far cheaper than a point light — one depth pass and one layer, against six and six — which
    // is why this defaults to "all of them" and pointShadowLights does not.
    int          spotShadowLights = 8;
    int          spotShadowSize   = 512;          // per casting light; each gets a full layer of one array texture
    float        spotShadowBias       = 0.0015f;
    float        spotShadowNormalBias = 0.0035f;
    SkyboxSettings skybox;                        // environment cubemap (background; IBL source later)
    glm::vec3 backgroundColor = glm::vec3(0.2f, 0.3f, 0.3f);
    // Editor camera gizmos: a wireframe camera (body, lens, short view frustum) at each scene camera, which is
    // also what makes a camera clickable in the viewport. Edit mode only.
    bool         cameraGizmos     = true;
    // The WINDOW's render resolution (the window target, view target 0 — what a shipped game renders).
    //   false (render.resolutionMode: fixed, the default): renderWidth x renderHeight, letterboxed into the
    //          window.
    //   true  (render.resolutionMode: followWindow): the window's own framebuffer size x resolutionScale, so
    //          the image fills the window at any shape. 2D content is still PLACED through renderWidth /
    //          renderHeight (the design resolution); a wider window shows more of the 2D world around it.
    // Editor views always follow their panel.
    bool         followWindow     = false;
    float        resolutionScale  = 1.0f;         // followWindow only: 0.25..2 (below 1 renders fewer pixels)
    // Post-processing (exposure, tonemap, gamma, FXAA) applies to the 3D world only. Sprites and text are
    // drawn straight into the display image after it, so they show their files' own pixels and their tints
    // as authored. true applies it to the whole frame, 2D included (render.postProcess2D).
    bool         postProcess2D    = false;
    // Sprite and material texture sampling (render.textureFilter / render.anisotropy). Live: changing it
    // re-filters every loaded texture. anisotropy is 2, 4, 8 or 16 and only read for Anisotropic; the GPU's own
    // maximum caps it.
    TextureFilter textureFilter   = TextureFilter::Trilinear;
    int           anisotropy      = 8;
    // Light range. A point or cone light set to an AUTOMATIC range stops where its attenuation curve
    // times its brightness falls to lightCutoff (render.lightCutoff; effectiveRange in RenderTypes.h); its
    // falloff is then windowed to reach exactly 0 there. Higher = shorter ranges, cheaper lighting, a slightly
    // shorter glow. lightCulling (render.lightCulling) gives the shader's light slots to the lights that can
    // reach the view, nearest and largest first, instead of the first ones in the scene. Live.
    float        lightCutoff      = 0.02f;
    bool         lightCulling     = true;
    // Draw every point and cone light's RANGE in the editor (render.lightRangeGizmos), not only the
    // selected one's. Off by default: a scene of lamps becomes a scene of spheres. Editor only.
    bool         lightRangeGizmos = false;
    // Print a [lightCulling] line whenever a view's light selection changes: lights leaving or coming
    // back into view, losing or winning a slot (render.lightCullingLog). Off by default; a debugging aid.
    bool         lightCullingLog  = false;
    // Colour each shadow-casting light's gizmo by what the shadow passes did with it in that view: green
    // casting, red culled, orange over budget, blue not shaded, purple shadows off (render.shadowCullIndicator).
    // Editor only; needs lightGizmos.
    bool         shadowCullIndicator = false;
    // On a Windows HDR desktop (windowed or borderless; not exclusive fullscreen), re-encode the finished
    // window so it looks as it does on an SDR monitor instead of washed out (render.hdrDesktopFix, on by
    // default). Automatic: nothing happens on an SDR display. See Services/DisplayColor.h.
    bool         hdrDesktopFix = true;
    // Cascaded shadow maps for the directional light. The view is split by distance into shadowCascades
    // ranges (1-kMaxShadowCascades), each with its own shadowMapSize map fitted to it: sharp near the camera,
    // coarser far away, out to cascadeDistance units. cascadeSplit blends an even split (0) with a logarithmic one
    // (1), which keeps the near cascades small. cascadeBlend is the fraction of each cascade's edge blended into the
    // next (and, for the last one, faded out). shadowCascades 1 is a single box of shadowExtent;
    // shadowDistance stays how far back along the light the depth camera sits.
    int          shadowCascades = 3;       // rebuilds the depth array on change
    float        cascadeDistance = 100.0f;
    float        cascadeSplit    = 0.75f;
    float        cascadeBlend    = 0.1f;
    // Per-light shadow resolution for point and cone lights. Each casting light renders at the level (full,
    // 1/2, 1/4, 1/8 of pointShadowSize / spotShadowSize) its reach covers on screen, so a distant lamp stops paying
    // for a full-size map. shadowLodScale is shadow texels per screen pixel of the light's reach: raise it for
    // sharper distant shadows, lower it for cheaper ones. shadowLod reallocates the shadow arrays (their mip levels).
    bool         shadowLod       = true;
    float        shadowLodScale  = 1.0f;
    // Shadow caching. A point / cone light's map, and a sun cascade, is reused from an earlier frame while
    // nothing in it changed: the light (position, direction, range, angle) and every shadow caster inside its reach
    // (mesh, material, transform). Animated (skinned) and vertex-deformed casters always count as changed.
    // shadowDistantRefresh: a map that DID change is refreshed at most 60 / 2^level times a second — level 1 at 30,
    // 2 at 15, 3 at 7.5 (the resolution level for lights, the cascade index for the sun) — so distant shadows
    // update less often. A light that moves is always redrawn at once. Live.
    bool         shadowCache          = true;
    bool         shadowDistantRefresh = true;
    // Camera frustum culling. A mesh whose object has a CullBox is not drawn in a view whose camera can't see
    // the box (opaque, transparent and debug passes, immediate draws such as a custom `shader:`; shadows still
    // cast). Built-in, material and animated meshes alike. Objects without one always draw. Follows
    // the per-view scope (Settings > Debug > Culling > Turn culling off in Scene and Camera views). Live.
    // frustumCullingLog prints an [objectCulling] line per view whenever its counts change. A debugging aid.
    bool         frustumCulling       = true;
    bool         frustumCullingLog    = false;
    // How each sun cascade's map is fitted to its slice of the view (render.cascadeFit: "stable" | "tight").
    // Stable (0): the smallest sphere round the slice; the map keeps its size as the camera turns, so shadow edges
    // stay still. Tight (1): the slice's own extent seen from the sun, its size rounded up in 10% steps: about
    // 1.4-2x the texel density (most with a low sun), but edges can shift a little when a turn changes the step.
    int          cascadeFit           = 0;
    // The animation culler. In Play, an Animator whose object has a CullBox the game camera can't see advances
    // its pose offscreenAnimationRate times a second (time banked, so timing is kept) instead of every frame.
    // Animator `alwaysAnimate` opts one out. Live.
    bool         animationCulling       = true;
    float        offscreenAnimationRate = 10.0f;   // pose updates per second while off screen
    // Draw every CullBox as a wireframe in the editor's Scene views (render.cullBoxGizmos), green where the
    // view draws it, red where it culls it. The Culling debug view shows them whatever this says. Editor only.
    bool         cullBoxGizmos          = false;
    // Screen-space ambient occlusion (render.ssao*), DEFERRED path only: creases, corners and contact points
    // receive less ambient and environment light. Darkens ambient only, never the direct lights. Live.
    //   ssaoRadius   world units searched around each pixel (larger: broader, softer shading)
    //   ssaoBias     view-space depth tolerance against self-occlusion speckle on flat surfaces
    //   ssaoSamples  samples per pixel, 4-64 (cost scales with it; the blur hides the noise of few)
    //   ssaoPower    strength: the visibility is raised to this power (1 = as computed, higher = darker)
    //   ssaoHalfRes  compute at half the view's width and height: a quarter of the cost, softer edges
    //   ssaoShow     show the occlusion alone, white = open (a tuning aid; not saved)
    bool         ssao        = true;
    float        ssaoRadius  = 0.5f;
    float        ssaoBias    = 0.025f;
    int          ssaoSamples = 16;
    float        ssaoPower   = 1.0f;
    bool         ssaoHalfRes = false;
    bool         ssaoShow    = false;
    // Clustered shading (render.clusteredShading). The view is split into cells (tiles x depth slices); each
    // pixel shades only the lights whose range reaches its cell. Serves the deferred lighting pass AND the forward
    // and transparent passes, which then have no 4 + 4 light cap. Needs GL 4.3 storage buffers; without them the
    // 4 + 4 light cap applies. Changing it recompiles the shaders.
    //   clusterTilesX     tiles across the view (down the view follows the aspect ratio), 1-64
    //   clusterSlices     depth slices, exponentially spaced, 1-64
    //   clusterFar        units: the last slice covers everything beyond
    //   clusterMaxLights  per cell; past it the farthest lights are left out (logged)
    //   clusterHeatmap    show each pixel's light count instead of the lit image (a tuning aid; not saved)
    bool         clusteredShading = true;
    int          clusterTilesX    = 16;
    int          clusterSlices    = 24;
    float        clusterFar       = 200.0f;
    int          clusterMaxLights = 128;
    bool         clusterHeatmap   = false;
    // Pick the grid per view (render.clusterAuto): tiles about 96 pixels wide (8-32 across, so a small editor
    // view gets fewer than a 4K window), 24 slices, up to 256 lights per cell. Off: the three values above.
    bool         clusterAuto      = true;
    // Assign the lights to the cells in a compute pass on the GPU (render.clusterGpuAssign) instead of on the
    // CPU. Off by default: the CPU assignment (nearest lights kept first when a cell is full; logs overflows) is
    // cheaper with the few lights most views keep; the GPU one wins with hundreds (the CPU one costs milliseconds with
    // ~1 000 overlapping lights).
    bool         clusterGpuAssign = false;
    // With clusterGpuAssign on, assign on the GPU only in views that keep at least clusterGpuThreshold point + cone
    // lights (render.clusterGpuAuto, render.clusterGpuThreshold); fewer assign on the CPU, where a handful of lights
    // costs less than the compute pass's fixed cost (one work group per cell, whatever the light count). Off: always
    // the GPU.
    bool         clusterGpuAuto      = true;
    int          clusterGpuThreshold = 32;
    // The cluster buffer (render.clusterBufferPool, clusterBufferStores, clusterBufferReserveMB):
    //   clusterBufferPool       a pool of stores allocated once and reused when the GPU is done with them (fenced),
    //                           so an upload neither allocates nor waits. Off: one store, reallocated every upload.
    //   clusterBufferStores     most stores the pool keeps (frames in flight x views need), 2-32; past it, an upload
    //                           waits for the oldest store.
    //   clusterBufferReserveMB  each store is allocated at least this big when made, so a larger view or grid later
    //                           doesn't reallocate it; 0 = as big as the views need. With the pool off, the one store.
    bool         clusterBufferPool      = true;
    int          clusterBufferStores    = 16;
    int          clusterBufferReserveMB = 0;
    // Mesh LOD: draw every model at this simplified level (render.lodForce; clamped to each model's last),
    // -1 = level 0. For checking each level by eye. Not saved.
    int          lodForce         = -1;
    // Mesh LOD: pick each object's level in the camera passes (render.meshLod). The coarsest level whose error
    // looks smaller than lodPixelError pixels (x the object's lodBias) from the camera is drawn. Off: level 0.
    bool         meshLod          = true;
    float        lodPixelError    = 1.0f;
    // Mesh LOD in the shadow passes (render.shadowMeshLod, with meshLod): each caster draws the coarsest level
    // whose error is under shadowLodTexels shadow-map texels (x its object's lodBias), from the map's own resolution,
    // so the choice doesn't depend on the view. Off: casters draw level 0.
    bool         shadowMeshLod    = true;
    float        shadowLodTexels  = 1.0f;
    // Each sun cascade's range and refresh rate.
    //   cascadeManualSplits  each cascade ends at cascadeEnds[i] units from the camera (increasing; the last one is how
    //                        far shadows reach, in place of cascadeDistance). Off: cascadeDistance and cascadeSplit.
    //   cascadeRefreshHz     how often a cascade whose casters changed (or whose box moved) may be redrawn; 0 = every
    //                        frame. With shadowDistantRefresh on (off: every cascade every frame). The defaults are
    //                        60 / 2^cascade. A cascade waiting for its turn shows its shadows late.
    bool         cascadeManualSplits = false;
    float        cascadeEnds[4]      = { 10.0f, 30.0f, 60.0f, 100.0f };
    float        cascadeRefreshHz[4] = { 0.0f, 30.0f, 15.0f, 7.5f };
    // Physically based shading (lib/brdf/cook_torrance.glsl, lib/specular_aa.glsl). All live.
    //   specularAA           widen the roughness where the normal turns within a pixel, so curved or distant shiny
    //                        surfaces don't sparkle (geometric specular antialiasing)
    //   specularAAVariance   how strongly (scales the normal's screen-space variance)
    //   specularAAThreshold  the most it may add, as roughness squared
    //   multiScatter         multi-scatter energy compensation: rough metals keep the light a single bounce loses
    //   specularOcclusion    reflections occluded by AO according to view angle and roughness, not by the AO alone
    bool         specularAA          = true;
    float        specularAAVariance  = 0.15f;
    float        specularAAThreshold = 0.2f;
    bool         multiScatter        = true;
    bool         specularOcclusion   = true;
    // Motion vectors, how far each pixel moved since last frame, for temporal effects (TAA, motion blur,
    // temporal upscaling). See motion-vectors.md.
    //   motionVectors      write them: each view gets two RG16F targets and the opaque passes a second output. Off
    //                      until something uses them; single-sample views only (none with MSAA)
    //   motionVectorsShow  replace the image with them, colour = direction, brightness = speed (a tuning aid; not saved)
    bool         motionVectors       = false;
    bool         motionVectorsShow   = false;
    // Temporal antialiasing (aa = TAA), live. TAA turns motion vectors on whatever motionVectors says.
    //   taaBlend    share of each new frame a still pixel takes (lower: smoother, slower to settle); moving pixels take more
    //   taaSharpen  sharpening of the result, 0 off
    float        taaBlend            = 0.1f;
    float        taaSharpen          = 0.2f;
    // Ambient occlusion method (ssao on, deferred path). GTAO shares ssaoRadius, ssaoPower, ssaoHalfRes and ssaoShow.
    // All live.
    //   gtaoSlices    directions searched per pixel per frame, 1-4
    //   gtaoSteps     samples per direction and side, 2-16
    //   gtaoTemporal  accumulate over frames (turns motion vectors on): more directions for the cost of one frame's
    AoMethod     aoMethod            = AoMethod::SSAO;
    int          gtaoSlices          = 2;
    int          gtaoSteps           = 6;
    bool         gtaoTemporal        = true;
    // Shadow cache: a map with a MOVING caster inside (its transform changed since last frame, or it animates) is
    // redrawn at once instead of waiting for its distant refresh, so moving shadows don't trail (and temporal effects
    // don't smear them). Waiting stays for other changes: the camera moving a cascade, objects appearing. Live.
    bool         shadowRefreshMoving = true;
    // PCF per light type, as shadowPcf is for the sun: 4 + 4 * radius taps per shaded pixel and light, 0 = one tap.
    // A file without them takes shadowPcf. Live.
    int          spotShadowPcf       = 1;
    int          pointShadowPcf      = 1;
    // Screen-space global illumination (deferred path): light bounced off what is on screen, gathered from last
    // frame's diffuse light. Turns motion vectors on. All live.
    //   ssgiIntensity  scale of the bounced light
    //   ssgiRadius     world units searched around each pixel
    //   ssgiThickness  how deep what the screen shows is assumed to be, world units: thinner lets light pass behind
    //   ssgiSlices     directions per pixel per frame, 1-4
    //   ssgiSteps      samples per direction and side, 2-16
    //   ssgiHalfRes    at half the view's width and height
    //   ssgiTemporal   accumulate over frames
    //   ssgiBounces    feed the bounced light back in: more bounces over frames
    //   ssgiShow       show the bounced light alone (a tuning aid; not saved)
    //   ssgiAo         take the ambient occlusion from the same search, in place of the AO pass (ssao still turns it
    //                  on, with ssaoPower and ssaoShow); off: the AO pass runs with its own settings
    //   ssgiAoRadius   that AO's radius, world units (at most ssgiRadius): occluders fade out over its outer part
    //   ssgiScreenReach  the most the search reaches on screen, a share of the view's width (0.05-1): a radius larger on
    //                  screen is cut to it
    //   ssgiFalloff    where the light falls to half strength, a share of ssgiRadius (0.1-4): higher keeps far light
    bool         ssgi                = false;
    float        ssgiIntensity       = 1.0f;
    float        ssgiRadius          = 2.0f;
    float        ssgiThickness       = 0.5f;
    int          ssgiSlices          = 2;
    int          ssgiSteps           = 8;
    bool         ssgiHalfRes         = true;
    bool         ssgiTemporal        = true;
    bool         ssgiBounces         = true;
    bool         ssgiShow            = false;
    bool         ssgiAo              = true;
    float        ssgiAoRadius        = 0.5f;
    float        ssgiScreenReach     = 0.13f;
    float        ssgiFalloff         = 0.5f;

    // Light units and exposure. Live.
    //   lightUnits              see LightUnits. Physical: a Light's lumens / lux are pre-exposed (multiplied by the
    //                           camera exposure before shading), with emissive and the environment, so the HDR
    //                           targets stay in range; render.exposure is not used
    //   exposureEV100           physical: the camera's exposure, EV at ISO 100 (sunny ~15, overcast ~12, interior ~7)
    //   exposureCompensation    physical: EV on top, manual or automatic; +1 is twice as bright
    //   skyEV100                physical: the camera EV at which the environment cubemap and its IBL show at their
    //                           file brightness
    //   emissiveEV100           physical: the same for emissive materials
    //   autoExposure            physical: the EV follows the measured brightness of the image (needs compute shaders)
    //   autoExposureMinEV/MaxEV the EV range it adapts within
    //   autoExposureSpeedUp     adaptation speed toward a brighter scene (higher is faster)
    //   autoExposureSpeedDown   the same toward a darker one
    //   autoExposureLowPercent  the darkest share of the image, in percent, left out of the measurement
    //   autoExposureHighPercent where the brightest share starts, in percent: above it is left out too
    //   hemisphereSky           sky colour of the hemisphere fallback (no environment cubemap) for a Light sun whose
    //                           Ambient is Render Settings; a legacy sun sets its own through its `ambient`. Scaled
    //                           like the sky in physical units
    LightUnits   lightUnits              = LightUnits::Artistic;
    float        exposureEV100           = 15.0f;
    float        exposureCompensation    = 0.0f;
    float        skyEV100                = 15.0f;
    float        emissiveEV100           = 15.0f;
    bool         autoExposure            = false;
    float        autoExposureMinEV       = 2.0f;
    float        autoExposureMaxEV       = 16.0f;
    float        autoExposureSpeedUp     = 3.0f;
    float        autoExposureSpeedDown   = 1.0f;
    float        autoExposureLowPercent  = 10.0f;
    float        autoExposureHighPercent = 90.0f;
    glm::vec3    hemisphereSky           = glm::vec3(0.05f);

    // Screen-space reflections (deferred path): stochastic rays from the G-buffer, read from last frame's lit colour,
    // blended over the environment's reflections by their confidence. Turns motion vectors on with ssrTemporal. Live.
    //   ssrMaxRoughness  surfaces rougher than this keep the environment's reflections (fading in over the last quarter)
    //   ssrHalfRes       trace at half the view's width and height; the resolve stays at full resolution
    //   ssrSteps         march steps per ray, 4-256: the ray's screen length is covered in this many strides
    //   ssrMaxDistance   world units a ray travels
    //   ssrThickness     world units a surface is assumed deep, behind what the screen shows (grows past 10 units)
    //   ssrReuse         rays each pixel reuses from its neighbours: 1, 4 or 9
    //   ssrStochastic    rays drawn from the roughness lobe; off: mirror rays, rough ones blurred by the colour mips
    //   ssrTemporal      accumulate over frames
    //   ssrSpatial       an edge-aware blur, wider on rough surfaces and short history
    //   ssrShow          a tuning view (not saved): 0 off, 1 reflections, 2 confidence, 3 hit distance, 4 PDF,
    //                    5 history length, 6 variance
    bool         ssr                     = false;
    float        ssrMaxRoughness         = 0.5f;
    bool         ssrHalfRes              = true;
    int          ssrSteps                = 32;
    float        ssrMaxDistance          = 50.0f;
    float        ssrThickness            = 0.3f;
    int          ssrReuse                = 4;
    bool         ssrStochastic           = true;
    bool         ssrTemporal             = true;
    bool         ssrSpatial              = true;
    int          ssrShow                 = 0;

    // Screen-space GI, estimated bounces (with ssgiBounces): the further bounces worked out at once from how enclosed
    // each pixel is and its diffuse colour, on top of the feedback. Brighter corners and enclosed spaces. Live.
    //   ssgiBounceStrength  scale of the enclosure term, 0-2 (capped so the feedback can't build up)
    bool         ssgiBounceEstimate      = false;
    float        ssgiBounceStrength      = 1.0f;

    // Screen-space reflections, denoiser (GLDenoiser). Live.
    //   ssrFilter            the spatial filter (with ssrSpatial): atrous (SVGF wavelet guided by the variance), nlm
    //                        (non-local means, compute shaders), bilateral (8 taps, the cheapest), blur (dual Kawase:
    //                        wide, cheap, not variance-guided), hybrid (two a-trous passes, then the blur where noise
    //                        remains)
    //   ssrFilterIterations  a-trous passes, or blur levels (blur, hybrid), 1-5: each doubles the reach
    //   ssrFirefly           before accumulating, scale single bright pixels down to the 3x3 median plus a few
    //                        deviations (stochastic rays only)
    //   ssrFilterFeedback    the first a-trous pass becomes the history (SVGF): cleaner, a little more lag
    DenoiseFilter ssrFilter              = DenoiseFilter::Blur;
    int          ssrFilterIterations     = 4;
    bool         ssrFirefly              = true;
    bool         ssrFilterFeedback       = false;

    // Voxel GI (deferred path, GL 4.3; experimental): the scene voxelised into camera-centred clipmaps
    // (a level when it moved or something in it changed), lit by the view's lights every frame, and cone-traced per
    // pixel into the far field of the ambient diffuse light. The levels follow from voxelMaxDistance, voxelSize and
    // voxelResolution, or are set one by one (voxelManualLevels; voxelLayout gives either). Live.
    //   voxelResolution  voxels per level edge, a multiple of 8 from 16 to 256 (automatic levels)
    //   voxelSize        the closest level's voxel edge, world units (automatic levels)
    //   voxelShow        a tuning view (not saved): 0 off, 1 diffuse colour, 2 normal, 3 emissive, 4 levels, 5 light,
    //                    6 the traced light alone, 7 the traced reflections alone; with voxelDirectional, 8 the faces
    //                    the voxels look out of, 9 where their light leaves
    bool         voxelGI                 = false;
    int          voxelResolution         = 64;
    float        voxelSize               = 0.2f;
    int          voxelShow               = 0;

    // Voxel GI, cone tracing (with voxelGI). Live.
    //   voxelIntensity    scale of the traced light
    //   voxelHalfRes      trace at half the view's width and height
    //   voxelMaxDistance  the GI distance (automatic levels): how far from the camera the levels reach and a cone
    //                     travels, world units; the voxel light fades out over its last 15%
    float        voxelIntensity          = 1.0f;
    bool         voxelHalfRes            = true;
    float        voxelMaxDistance        = 50.0f;

    // Voxel GI, the levels (cascades) one by one (with voxelManualLevels). Each level spans its voxel size x its
    // resolution around the camera, at least kVoxelLevelGrowth x the previous one's reach (voxelLayout raises its voxel
    // otherwise); the last one's reach is the GI distance.
    //   voxelLevels     how many, 1-6
    //   voxelLevelSize  each level's voxel edge, world units (increasing)
    //   voxelLevelRes   each level's voxels per edge, a multiple of 8 from 16 to 256 (8x cheaper per halving)
    bool         voxelManualLevels       = false;
    int          voxelLevels             = 4;
    float        voxelLevelSize[6]       = { 0.2f, 0.4f, 0.8f, 1.6f, 3.2f, 6.4f };
    int          voxelLevelRes[6]        = { 64, 64, 64, 64, 64, 64 };

    // Voxel GI, multiple bounces (with voxelGI). Live.
    //   voxelBounces         each voxel also reflects the light the other voxels send it, fed back each time a level
    //                        is lit, so the bounces add up over frames
    //   voxelBounceStrength  scale of that reflected light, 0-1 (1: as the surfaces' colour reflects it)
    bool         voxelBounces            = false;
    float        voxelBounceStrength     = 1.0f;

    // Voxel GI, reflections (with voxelGI). Live.
    //   voxelReflections  each pixel's reflection traced too: one cone as wide as its specular lobe, which replaces the
    //                     environment's specular where it meets voxels (screen-space reflections still win where they
    //                     hit). Without it, metals reflect only the environment map.
    bool         voxelReflections        = true;

    // Voxel GI, the denoiser's spatial filter for the traced light (with voxelGI). Live.
    //   voxelFilter  blur (dual Kawase, edge-aware: wide and cheap), hybrid (two a-trous passes, then the blur where
    //                noise remains) or atrous (SVGF wavelet guided by the variance); others read as blur
    //                gaussian (separable 9-tap, depth-aware) is the default: the steadiest on the cones' noise
    DenoiseFilter voxelFilter            = DenoiseFilter::Gaussian;
    //   voxelEdgeAware  the traced light kept to the surface it was traced for: the blur and the upsample weigh taps
    //                   by plane distance and normals, and each half-resolution pixel is traced from the pixel its
    //                   depth comes from (no halo around objects). Off: depth-only filtering, to compare.
    bool         voxelEdgeAware          = true;
    //   voxelDirectional  each voxel also keeps the direction its light leaves in (which faces of it were lit): a thin
    //                     wall lit on one side no longer glows on the other. Costs about as much memory again as the
    //                     light, and lights each face of a two-sided voxel on its own. Changing it reallocates the
    //                     levels (they are voxelised again). Off: the light leaves a voxel in every direction.
    bool         voxelDirectional        = true;

    // Screen-space GI, denoising (with ssgi). Live.
    //   ssgiDenoiser  the shared denoiser (as SSR and voxel GI): accumulation (ssgiTemporal) with the far-field
    //                 visibility alongside, then the spatial filter below. Off: a simpler accumulation and 4x4 blur,
    //                 to compare
    //   ssgiFilter    its spatial filter: blur (dual Kawase, edge-aware: wide and cheap), hybrid (two a-trous passes,
    //                 then the blur where noise remains) or atrous (SVGF wavelet guided by the variance: keeps the most
    //                 detail where the history has settled); others read as blur
    bool          ssgiDenoiser           = true;
    DenoiseFilter ssgiFilter             = DenoiseFilter::Gaussian;   // the steadiest; SSR keeps the blur (rough metals)

    // The denoiser's additions (GLDenoiser::Params::noiseGuided / stabilize), per feature. Live.
    //   ssrNoiseGuided / ssgiNoiseGuided  the blur filter is mixed in by the noise left in each pixel's accumulated
    //                                     mean: wide where the history is new or noisy, little where it settled, so
    //                                     detail is kept (blur only; off: the blur everywhere)
    //   ssrStabilize / ssgiStabilize      after the spatial filter, a short accumulation of its result clamped to its
    //                                     own 3x3 range: removes the shimmer the filter leaves (needs accumulate)
    bool          ssrNoiseGuided         = true;
    bool          ssrStabilize           = true;
    bool          ssgiNoiseGuided        = true;
    bool          ssgiStabilize          = true;
    //   ssrNoiseThreshold / ssgiNoiseThreshold  with the noise-guided blur, the noise left (deviation of the
    //                                           accumulated mean) where the blur starts; fully in at 5x. Lower:
    //                                           more blur, smoother; higher: more detail, more noise kept.
    //                                           Experimental: little difference low, a dither pattern high
    float         ssrNoiseThreshold      = 0.003f;
    float         ssgiNoiseThreshold     = 0.003f;
    //   ssgiFirefly  the denoiser's firefly clamp on screen-space GI (pixels above the 3x3 median + 3 deviations
    //                scaled down). Off by default: GI's light is sparse (few directions reach a lit surface),
    //                so the clamp clips real light, most of all the far bounces, and the feedback compounds it
    bool          ssgiFirefly            = false;

    // Voxel GI, consistent levels (with voxelGI). Live.
    //   voxelSolidMips  a level's mips keep the most opaque of each 2x2x2 and the light of what is there, as the next
    //                   level's own voxels hold it: the cones see the same walls on both sides of a level boundary
    //                   (no jump, less pop-in) and walls stay solid at a distance (less leaking). Small objects block a
    //                   little more from far away. Off: the mips average light and opacity.
    //                   Experimental, off: more contrast but less accurate, and walls still leak
    bool          voxelSolidMips         = false;

    // Voxel probes (with voxelGI; experimental): a box of probes around the camera, each gathering the voxels' light
    // in fixed directions out to the GI distance. Groundwork for probe GI: traced and shown, it does not light the
    // image yet. Plain settings, no presets: a game's graphics menu changes them through IRenderer::applySettings.
    // Live.
    //   voxelProbes           trace the probes (once per frame, after the voxels are lit)
    //   voxelProbeRes         probes per edge of the box, 16, 32 or 64 (others: the nearest)
    //   voxelProbeDirections  directions per probe: 8 or 32 (others: the nearest)
    //   voxelProbeExtent      the box's edge, world units, centred on the camera; independent of the voxel levels
    //                         (which provide the light: probes past the voxels' reach gather nothing)
    //   voxelProbeShow        a tuning view (not saved): 0 off, 1 each probe's mean light, 2 the light from each
    //                         direction, 3 each direction's transmittance
    //   voxelProbeBoxes       trace probe GI's relightable boxes (ProbeVolume Relightable) from the voxels: their probes
    //                         gather the voxels' light (and see the sky) in place of the baked light and the surfel
    //                         relight, again while the voxel light changes. Independent of voxelProbes (the camera box);
    //                         on with render.probeGIRelight
    //   voxelProbeBoxBlend    a new trace's share of what a box probe held (0.02-1): lower fades changes in more slowly
    //                         and smoothly; the boxes keep tracing until it settles
    //   voxelProbeBoxBudget   probes traced per frame at most, over every traced box (256-262144): at or above their
    //                         probes, every probe each frame
    bool          voxelProbes            = false;
    int           voxelProbeRes          = 32;
    int           voxelProbeDirections   = 8;
    float         voxelProbeExtent       = 16.0f;
    int           voxelProbeShow         = 0;
    bool          voxelProbeBoxes        = true;
    float         voxelProbeBoxBlend     = 0.1f;
    int           voxelProbeBoxBudget    = 16384;

    // Voxel GI, precomputed voxels (with voxelGI). Live.
    //   voxelSource      dynamic: every mesh voxelised while the game runs; static: the loaded scenes' voxel bakes
    //                    (Scene > Bake voxels) copied into the levels, which become the project's bake levels
    //                    (voxelLayoutBaked), and only what isn't baked voxelised on top. Without a bake loaded, as dynamic
    //   voxelBakeMemory  MB of GPU memory the baked chunks may take; the chunks no level's box needs go first
    VoxelSource   voxelSource            = VoxelSource::Dynamic;
    int           voxelBakeMemory        = 256;
    //   voxelBakeShow    a tuning view (not saved), Scene views only: 0 off, k the chunk outlines of bake level k - 1
    //                    around the camera (green on the GPU, grey not, red where two scenes' bakes overlap)
    int           voxelBakeShow          = 0;

    // Voxel GI, light cache (with voxelGI). Live.
    //   voxelLightCache  the levels are lit again only while what their light comes from changes (the lights, the
    //                    casters, the exposure by more than two stops, the settings, the voxels), and for a few rounds
    //                    after so the bounces settle: a still scene costs no lighting. Off: level 0 every frame and the
    //                    others in turn
    //   voxelShadowMaps  off (default): the voxels are lit by every contributing light that reaches the clipmap, each
    //                    shadowed by a ray through the voxels, so their light doesn't depend on the camera (cacheable).
    //                    On: by the view's selected lights and its shadow maps (sun cascades, point / cone maps):
    //                    sharper near the camera, but relit whenever the camera changes the selection or the maps
    bool          voxelLightCache        = true;
    bool          voxelShadowMaps        = false;

    // Probe GI (deferred path, GL 4.3; experimental): the scenes' probe boxes (ProbeVolume components, baked in the
    // editor) light what is inside them: the far field of the pixels there, in place of the environment's diffuse.
    // With voxel GI on too, the probes win inside the boxes and the voxels light the rest (their edges, what is outside
    // them). Live.
    //   probeGI           on / off
    //   probeGIIntensity  a multiplier on the probes' light
    //   probeGIRelight    relightable boxes (ProbeVolume Relightable, baked with surfels): the Realtime lights (not
    //                     Static, Contribute to GI on) add their bounce at runtime. Off: those boxes give their baked
    //                     light only
    //   probeGIRelightBudget  probes relit per frame at most, when the lights reaching a box change (spread over frames)
    //   probeGIRelightBounces bounces of the relit light past the first (0-4): each adds a pass round the box
    //   probeGISharedSurfels  boxes baked with shared surfels (ProbeVolume Shared surfels) are lit from them: every
    //                     light, the sky and the bounces, in place of the baked light (experimental). Off: such a box
    //                     is relit like any relightable box (its own surfels, or traced from the voxels)
    //   probeGIDistance   boxes farther than this from the camera are not loaded on the GPU (memory; the 8-box limit counts
    //                     loaded ones); 0: every box
    //   probeGIShow       a tuning view (not saved): 0 off, 1 the probes as spheres showing their light, 2 the probes'
    //                     state (green in use, blue moved out of geometry, red inside geometry, grey not baked), 3 the
    //                     probes' light on each pixel, 4 the probes' level (adaptive probes), 5 their surfels (what
    //                     each probe sees: albedo, blue sky; magenta without surfels), 6 their relit light alone, 7 the
    //                     same as a heat map (which probes the Realtime lights reach, and how strongly)
    bool          probeGI                = false;
    float         probeGIIntensity       = 1.0f;
    float         probeGIDistance        = 0.0f;
    bool          probeGIRelight         = true;
    int           probeGIRelightBudget   = 1024;
    int           probeGIRelightBounces  = 2;
    bool          probeGISharedSurfels   = true;
    int           probeGIShow            = 0;

    // Surfel GI (deferred path, GL 4.3; experimental): its own GI, without probes or voxels. Points on the Static
    // surfaces (shared surfels, baked for now with ProbeVolume > Relightable + Shared surfels) lit by every light
    // through the shadow maps, bouncing light between them through baked links; the pixels on those surfaces take
    // their light directly (the far field, in place of the environment's diffuse; probe GI or voxel GI where no surfel
    // covers). Fixed in the world: moving the camera changes nothing. Live.
    //   surfelGI          on / off
    //   surfelGIIntensity a multiplier on the surfels' light
    //   surfelGIBounce    the surfels' bounce from each other (surfel to surfel links); off: from the boxes' probes
    //   surfelGIShare     light sharing passes (0-4): each averages every surfel's bounce with its neighbours' (baked
    //                     with the surfels); more: smoother, wider
    //   surfelGIDepth     the depth test: a pixel takes a surfel's light only as far as the surfel sees it (its baked
    //                     radial depth, a smooth Chebyshev test): no light through walls or round corners
    //   surfelGILight     the surfels' light reaches the pixels (the blend over the far field). Off: Surfel GI keeps
    //                     its surfels lit (relight, bounce, sharing, the probes that read them, the views and the
    //                     report) but the surfaces take nothing from them directly: probe GI (or voxel GI) lights them
    //   surfelGICoarse    coarse blend (0-1): the pixels blend the surfels' coarser levels (groups of surfels in cells
    //                     2 and 4 times as wide, their mean bounce) under the surfels, at this share and its square,
    //                     read from a field made at relight at the corners round the surfels; evens out single
    //                     surfels and fills gaps. 0: the surfels alone
    //   surfelGIShow      a tuning view (not saved), on the surface: 0 off, 1 the surfels' light on each pixel alone
    //                     (blended, as the image gets it); unblended, each pixel its nearest surfel: 2 a colour per
    //                     surfel, 3 the light leaving it, 4 its albedo; 5 how much the surfels cover each pixel
    //                     (grey, after the depth test); 6 the share of the nearest surfel's links seeing nothing
    //                     (green none, red all); 7 the bounce arriving at it (after light sharing), 8 that bounce's
    //                     confidence; 9 the half-resolution path (green upsampled, red per pixel, by the cover);
    //                     10 the reflection's far field as the shading takes it (surfelGIReflections; no SSR);
    //                     11 the traced reflections alone (surfelGIReflectTrace: what the rays hit, blurred).
    //                     Dark magenta where none covers
    bool          surfelGI               = false;
    float         surfelGIIntensity      = 1.0f;
    bool          surfelGIBounce         = true;
    int           surfelGIShare          = 2;
    bool          surfelGIDepth          = true;
    bool          surfelGILight          = true;
    float         surfelGICoarse         = 0.5f;
    //   surfelGIStaticShadows  the surfels' relight ignores small moving shadow casters (a character, an animated
    //                     prop): a light with none larger than surfelGICasterSize in reach is read from its static copy
    //                     (the shadow cache's static / dynamic split: the casters that haven't moved lately, where
    //                     current) and the relight sun map holds those only, so small movers neither relight the
    //                     surfels every frame nor leave their shadow in their bounce. A light (or the sun map) with a
    //                     larger mover in reach is read whole and relights as that mover moves. Needs the shadow cache
    //                     and its static split (else as off). Off: every caster, as the views' shadows
    bool          surfelGIStaticShadows  = true;
    //   surfelGICasterSize  the size (world units, the diagonal of its bounds) from which a moving caster still
    //                     shadows the surfels and relights them as it moves (with surfelGIStaticShadows). 0: every one
    float         surfelGICasterSize     = 3.0f;
    //   surfelGIPartialRelight  when only point or cone lights changed (moved, switched, recoloured, a large mover in
    //                     their shadow), the surfels' relight runs only over the surfels inside those lights' reach
    //                     (where they were and are), then, a hop each relight, over the surfels reading the ones whose
    //                     light moved by more than 2% (their links, their coarser levels' readers, light sharing), up
    //                     to Relight bounces hops. The sun, the sky, the settings or a first relight: every surfel.
    //                     Needs Surfel to surfel bounce. Off: every surfel each pass (to compare)
    bool          surfelGIPartialRelight = true;
    //   surfelGIHalf      the surfels' light on the pixels computed at half resolution (a quarter of the pixels) and
    //                     upsampled by depth and facing, the normal-map shading still per pixel; a pixel none of its
    //                     four half-resolution samples matches (a silhouette, a thin part) computes it itself. Off:
    //                     every pixel computes it (to compare)
    bool          surfelGIHalf           = true;
    //   surfelGIFilter    the surfels' light filtered in space before the lighting pass reads it (at half resolution
    //                     before the upsample; with surfelGIHalf off computed at full resolution for it)
    //                     (GLDenoiser, no accumulation: it has no noise), kept to each surface by the surfels' normal,
    //                     weighted by their cover. Smooths what the per-pixel blend leaves (dots at bends, the
    //                     surfels' round weights). Off: as blended
    //   surfelGIFilterType  the filter, as ssrFilter: bilateral, atrous, nlm, blur (dual Kawase, the default),
    //                     hybrid, gaussian
    //   surfelGIFilterLevels  a-trous passes, blur levels or Gaussian pairs, 1-5: each doubles the reach
    //   surfelGIFilterTemporal  the filtered light accumulated briefly over frames with the motion vectors (8 frames
    //                     at most, clamped to its neighbourhood): the blur's coarse levels don't flicker as the camera
    //                     moves; a relight shows within a few frames. Turns motion vectors on
    //   surfelGIFilterStabilize  after it, the stabilize pass (a second short accumulation, tight 3x3 clamp), as the
    //                     reflections' (needs surfelGIFilterTemporal)
    //   surfelGIFilterFeedback  the filtered result becomes the history (as ssrFilterFeedback): the accumulation then
    //                     also averages what the filter itself changes from frame to frame (the blur's coarse levels
    //                     sliding with the camera, each coarse texel's surface switching), which accumulating before
    //                     the filter can't. Steadiest at high levels; a little more lag (needs surfelGIFilterTemporal)
    bool          surfelGIFilter         = false;
    DenoiseFilter surfelGIFilterType     = DenoiseFilter::Blur;
    int           surfelGIFilterLevels   = 3;
    bool          surfelGIFilterTemporal = true;
    bool          surfelGIFilterStabilize = true;
    bool          surfelGIFilterFeedback = true;
    //   surfelGIReflections  where the surfels light the surfaces, their reflection is no longer the open sky: rough
    //                     surfaces reflect the surfels' light, the rest the environment's reflection scaled (per
    //                     channel) by the surfels' light over the environment's diffuse light there, and voxel
    //                     reflections' sharp part matched to the surfels likewise. Screen-space reflections still
    //                     win where they hit. Off: the environment (or voxel reflections) alone
    bool          surfelGIReflections    = true;
    //   surfelGIReflectTrace  with surfelGIReflections: each pixel's reflection traced through the surfels (a cone of
    //                     its lobe, the surfels and then their coarser levels as it widens), at half resolution, the
    //                     light leaving what it hits, blurred by roughness: off-screen reflections of the Static
    //                     surfaces, as detailed as the surfels. A miss keeps the matched environment. Under
    //                     screen-space reflections. Lobes wide enough for the surfels' diffuse light aren't traced
    bool          surfelGIReflectTrace   = true;
    //   surfelGIReflectDistance  how far the traced reflections reach, world units (they fade out over the last fifth)
    float         surfelGIReflectDistance = 8.0f;
    //   surfelGIReflectSpatial  the traced reflections filtered in space (GLDenoiser, no accumulation: the trace has
    //                     no noise), reach and weights by roughness: mirror-like pixels stay sharp. Off: as traced
    //   surfelGIReflectFilter   the filter, as ssrFilter: bilateral, atrous, nlm, blur (dual Kawase, the default),
    //                     hybrid, gaussian
    //   surfelGIReflectLevels   a-trous passes, blur levels or Gaussian pairs, 1-5: each doubles the reach
    bool          surfelGIReflectSpatial = true;
    DenoiseFilter surfelGIReflectFilter  = DenoiseFilter::Blur;
    int           surfelGIReflectLevels  = 3;
    int           surfelGIShow           = 0;
    //   surfelGIReport    not saved: raised by the GI page's Log dark surfels; each new value logs the surfel report
    //                     once (GLProbeGI::logSurfelReport)
    int           surfelGIReport         = 0;

    // Bloom (both paths; 3D only, like the rest of the post pass): light from very bright pixels spreading into its
    // surroundings, mixed into the HDR image before tone mapping. Live.
    //   bloom               on / off
    //   bloomMethod         dualKawase (a chain of half-size levels and back, every level added) | gaussian (a
    //                       separable 9-tap Gaussian ping-ponged at half resolution)
    //   bloomIntensity      how much is mixed in: without a threshold the image moves toward its blurred copy (its
    //                       energy kept); with one the bloom is added on top
    //   bloomThreshold      exposed luminance under which nothing blooms; 0 = every pixel blooms a little
    //   bloomKnee           the soft region around the threshold, its half-width
    //   bloomLevels         dualKawase: half-size levels, 1-kMaxBloomLevels (each doubles the reach)
    //   bloomGaussianPasses gaussian: horizontal + vertical pass pairs, 1-10
    bool          bloom                  = false;
    BloomMethod   bloomMethod            = BloomMethod::DualKawase;
    float         bloomIntensity         = 0.05f;
    float         bloomThreshold         = 0.0f;
    float         bloomKnee              = 0.5f;
    int           bloomLevels            = 5;
    int           bloomGaussianPasses    = 5;

    // Shadow normal offset, per light type: the shadow lookup moves along the surface normal by this many shadow-map
    // texels x sin of the angle to the light (lib/shadows.glsl shadowOffsetPos). Removes acne and banding at grazing
    // angles without the light leak a larger depth bias brings; a surface facing the light gets no offset. Sun and
    // spot also grow it by half their PCF radius. 0 = off. Live.
    float         shadowNormalOffset      = 1.0f;
    float         spotShadowNormalOffset  = 1.0f;
    float         pointShadowNormalOffset = 1.0f;

    // Shadow cache, static / dynamic split (with shadowCache; needs GL 4.3 or ARB_copy_image). Each cached map keeps a
    // copy holding only its static casters, so when only moving casters changed the copy is put back on the GPU and
    // just those are drawn: a moving object costs its own shadow, not a redraw of everything around it. A caster is
    // dynamic while it moved within the last `shadowSettleFrames` engine frames, and always when skinned or vertex
    // deformed (which then no longer keep a map from being cached). Starting or stopping costs one full redraw of the
    // maps it is in. Doubles the memory of the shadow maps. `shadowStaticSplit` rebuilds the shadow targets; the
    // frame count is live.
    bool          shadowStaticSplit       = true;
    int           shadowSettleFrames      = 60;

    // Alpha modes: BLEND meshes cast a dithered, partial shadow instead of none (`blendShadows`). DITHERED materials
    // (soft alpha drawn in the opaque passes) need TAA to look smooth; without it `ditherFallback` 0 draws them as MASK
    // cutouts, 1 keeps a fixed dither pattern. Both live.
    bool          blendShadows            = true;
    int           ditherFallback          = 0;

    // Supersampling (aa = SSAA): the 3D is drawn `ssaaFactor` times larger on each axis (2: 4 samples a pixel, 3: 9,
    // 4: 16) and box-filtered down to the view's size before bloom, exposure and the tonemap. Costs the factor squared
    // in fill rate and in the 3D targets' memory. Rebuilds the targets.
    int           ssaaFactor              = 2;
};

/// Most half-size levels bloom's dual Kawase chain uses (RenderSettings::bloomLevels).
inline constexpr int kMaxBloomLevels = 6;

/// Most voxel GI levels (GLVoxelGI::kMaxLevels); the size of RenderSettings::voxelLevelSize / voxelLevelRes.
inline constexpr int kMaxVoxelLevels = 6;
/// A voxel GI level's voxels per edge: a multiple of kVoxelResolutionStep (its mips halve it exactly at least three
/// times) from kMinVoxelResolution to kMaxVoxelResolution.
inline constexpr int kVoxelResolutionStep = 8;
inline constexpr int kMinVoxelResolution  = 16;
inline constexpr int kMaxVoxelResolution  = 256;

// Helpers for features DrakarLite doesn't have yet (voxel GI, physical lights, motion vectors).
// Uncomment each one when its feature is added.
//
// /// Voxel GI's levels.
// /// - Automatic: each level's voxel twice the one before's, from voxelSize, every level voxelResolution voxels per edge,
// ///   as few levels as reach voxelMaxDistance from the camera. When that takes more than kMaxVoxelLevels, the closest
// ///   voxel grows until the last level reaches it (`sizeRaised`).
// /// - One by one (voxelManualLevels): voxelLevels levels from voxelLevelSize / voxelLevelRes (sizes kept increasing);
// ///   the GI distance is the last level's reach. Each level reaches at least kVoxelLevelGrowth x the one before's: a box
// ///   inside (or barely outside) the previous one would cost all its memory for a layer the cones hardly read, so its
// ///   voxel grows until it does (`raised`). Two levels set alike therefore extend the reach.
// inline constexpr float kVoxelLevelGrowth = 1.25f;
// struct VoxelLayout {
//     int   levels     = 1;
//     float sizes[kMaxVoxelLevels] = {};   ///< each level's voxel edge, world units
//     int   res[kMaxVoxelLevels]   = {};   ///< and voxels per edge
//     float distance   = 50.0f;            ///< the GI distance: how far the cones travel, where the light has faded out
//     bool  sizeRaised = false;            ///< automatic: the closest voxel is larger than voxelSize
//     bool  raised[kMaxVoxelLevels] = {};  ///< one by one: this level's voxel grew to reach past the one before
//
//     float size(int l) const { return sizes[l]; }
//     float halfSpan(int l) const { return sizes[l] * float(res[l]) * 0.5f; }   ///< from the centre to the box's side
// };
// /// A resolution as used: rounded to the nearest multiple of kVoxelResolutionStep, within the range.
// inline int voxelResolutionRound(int r) {
//     const int s = kVoxelResolutionStep;
//     return std::clamp((r + s / 2) / s * s, kMinVoxelResolution, kMaxVoxelResolution);
// }
// /// Bytes of GPU memory a level of `res` voxels per edge holds: three 4-byte surface images and the 8-byte light image
// /// with its mips (about 8/7 of the top one).
// inline double voxelLevelBytes(int res) { return double(res) * res * res * (12.0 + 8.0 * 8.0 / 7.0); }
// inline VoxelLayout voxelLayout(const RenderSettings& s) {
//     VoxelLayout v;
//     if (s.voxelManualLevels) {
//         v.levels = std::clamp(s.voxelLevels, 1, kMaxVoxelLevels);
//         for (int l = 0; l < v.levels; ++l) {
//             v.sizes[l] = std::max(s.voxelLevelSize[l], l > 0 ? v.sizes[l - 1] : 0.01f);
//             v.res[l]   = voxelResolutionRound(s.voxelLevelRes[l]);
//             const float least = l > 0 ? v.halfSpan(l - 1) * kVoxelLevelGrowth : 0.0f;
//             if (v.halfSpan(l) < least * (1.0f - 1e-4f)) {
//                 v.sizes[l]  = least / (float(v.res[l]) * 0.5f);
//                 v.raised[l] = true;
//             }
//         }
//         v.distance = v.halfSpan(v.levels - 1);
//         return v;
//     }
//     const int   res   = voxelResolutionRound(s.voxelResolution);
//     float       size0 = std::max(s.voxelSize, 0.01f);
//     const float reach = std::max(s.voxelMaxDistance, 0.01f);
//     // Level l reaches size0 x 2^l x res/2; the epsilon keeps an exact fit (50 / 6.4 = 8 -> 4 levels) from a fifth.
//     const float needed = std::log2(reach / (size0 * float(res) * 0.5f));
//     v.levels = std::clamp((int)std::ceil(needed - 1e-4f) + 1, 1, kMaxVoxelLevels);
//     if (needed - 1e-4f > float(kMaxVoxelLevels - 1)) {
//         size0        = reach / (float(res) * 0.5f * float(1 << (kMaxVoxelLevels - 1)));
//         v.sizeRaised = true;
//     }
//     for (int l = 0; l < v.levels; ++l) {
//         v.sizes[l] = size0 * float(1 << l);
//         v.res[l]   = res;
//     }
//     v.distance = reach;
//     return v;
// }
//
// /// The levels with the Static voxel source: the bake's voxel sizes (level l's `baseSize` x 2^l), at the render settings'
// /// resolution (one by one: each level's own), and as many of the bake's `levels` as the settings ask for: one by one,
// /// voxelLevels; automatic, as few as reach the GI distance, which stays the distance (capped at the last level's reach).
// inline VoxelLayout voxelLayoutBaked(const RenderSettings& s, float baseSize, int levels) {
//     VoxelLayout v;
//     const int most = std::clamp(levels, 1, kMaxVoxelLevels);
//     for (int l = 0; l < most; ++l) {
//         v.sizes[l] = baseSize * float(1 << l);
//         v.res[l]   = voxelResolutionRound(s.voxelManualLevels ? s.voxelLevelRes[l] : s.voxelResolution);
//     }
//     const float reach = std::max(s.voxelMaxDistance, 0.01f);
//     if (s.voxelManualLevels) {
//         v.levels = std::clamp(s.voxelLevels, 1, most);
//     } else {
//         v.levels = most;
//         for (int l = 0; l < most; ++l)
//             if (v.halfSpan(l) >= reach * (1.0f - 1e-4f)) { v.levels = l + 1; break; }
//     }
//     v.distance = s.voxelManualLevels ? v.halfSpan(v.levels - 1) : std::min(reach, v.halfSpan(v.levels - 1));
//     return v;
// }
//
// /// The exposure multiplier of a camera at `ev100`: 1 / (1.2 × 2^EV100), the saturation-based form.
// inline float exposureFromEV100(float ev100) { return 1.0f / (1.2f * std::exp2(ev100)); }
//
// /// The exposure an automatic light range is measured against. Physical units: the manual EV with compensation, fixed
// /// so ranges don't move while auto exposure adapts. Artistic: 1.
// inline float rangeReferenceExposure(const RenderSettings& s) {
//     return s.lightUnits == LightUnits::Physical ? exposureFromEV100(s.exposureEV100 - s.exposureCompensation) : 1.0f;
// }
//
// /// render.lightCutoff in the lights' own units: an automatic range ends where a light, times the reference exposure,
// /// falls to the cutoff. Pass this to effectiveRange wherever a range is shown or used.
// inline float lightCutoffInUnits(const RenderSettings& s) {
//     return s.lightCutoff / std::max(rangeReferenceExposure(s), 1e-12f);
// }
//
// /// Motion vectors are needed: their own setting, TAA, or in the deferred path temporal GTAO, screen-space GI,
// /// accumulated screen-space reflections or voxel GI.
// inline bool wantsMotionVectors(const RenderSettings& s) {
//     return s.motionVectors || s.aa == AntiAliasing::TAA
//         || (s.renderPath == RenderPath::Deferred && s.ssao && s.aoMethod == AoMethod::GTAO && s.gtaoTemporal)
//         || (s.renderPath == RenderPath::Deferred && s.ssgi)
//         || (s.renderPath == RenderPath::Deferred && s.ssr && s.ssrTemporal)
//         || (s.renderPath == RenderPath::Deferred && s.voxelGI)
//         || (s.renderPath == RenderPath::Deferred && s.surfelGI && s.surfelGIFilter && s.surfelGIFilterTemporal);
// }

/// Resolution levels a point / cone shadow can drop to: full, 1/2, 1/4, 1/8, never below 64 texels.
inline constexpr int kMaxShadowLodLevels = 4;

/// Most cascades the directional shadow may use; the shader's MAX_SHADOW_CASCADES in lib/shadows.glsl.
inline constexpr int kMaxShadowCascades = 4;
static_assert(kMaxShadowCascades == 4, "RenderSettings::cascadeEnds / cascadeRefreshHz hold one entry per cascade");
