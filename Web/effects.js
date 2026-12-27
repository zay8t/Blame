// High-end drawing for the browser version. Used at Detail High and Ultra; Low and Medium skip all of it.
//   clearcoat flakes, puddle reflections, water ripples, parallax depth, cascaded shadows,
//   sun shafts, smoke, heat haze, per-object motion blur and translucent leaves.
// Units are the game's centimetres, in three.js axes (y up).
'use strict';
const SPLITS = [1300, 4200, 14000];          // where each shadow cascade ends, in cm from the camera
const FX = {
  level: 0,                                   // 0 off, 1 high, 2 ultra
  u: { fxWet: { value: 0 }, fxReflect: { value: null }, fxReflectOn: { value: 0 }, fxRes: { value: new THREE.Vector2(1, 1) }, fxRipple: { value: null }, fxRippleAt: { value: new THREE.Vector3(0, 0, 1) }, fxTime: { value: 0 }, fxLamp: { value: new THREE.Vector3() }, fxLampPower: { value: 0 } },
};

// ------------------------------------------------------------ cascaded shadows
// Three copies of the sun each draw a shadow map for one range of distance. This makes each copy light only its own range.
THREE.ShaderChunk.lights_fragment_begin = THREE.ShaderChunk.lights_fragment_begin.replace(
  'getDirectionalLightInfo( directionalLight, directLight );',
  `getDirectionalLightInfo( directionalLight, directLight );
#if NUM_DIR_LIGHTS == 3
{ float fxd = vViewPosition.z; float fxs[4]; fxs[0] = 0.; fxs[1] = ${SPLITS[0]}.; fxs[2] = ${SPLITS[1]}.; fxs[3] = 1e9;
directLight.color *= smoothstep( fxs[ UNROLLED_LOOP_INDEX ] * .88 - .01, fxs[ UNROLLED_LOOP_INDEX ] + .01, fxd ) * ( 1. - smoothstep( fxs[ UNROLLED_LOOP_INDEX + 1 ] * .88, fxs[ UNROLLED_LOOP_INDEX + 1 ], fxd ) ); }
#endif`);

FX.sun = class {
  constructor(scene, main) {
    this.scene = scene; this.main = main; this.lights = [main, main.clone(), main.clone()]; this.dir = main.position.clone().normalize();
    this.lights.forEach((l, i) => {
      l.shadow.mapSize.setScalar(i ? 1024 : 1536); l.shadow.bias = -.0006; l.shadow.normalBias = [3, 9, 26][i]; const c = l.shadow.camera; c.near = 10; c.far = 26000; l.shadow.radius = 2;
    });
  }
  set(on) { this.on = on; this.lights.forEach((l, i) => { l.castShadow = on; if (i) on ? this.scene.add(l, l.target) : this.scene.remove(l, l.target); }); this.scene.add(this.main.target); }
  update(cam) {
    if (!this.on) return; const f = new THREE.Vector3(), up = new THREE.Vector3(0, 1, 0), m = new THREE.Matrix4(), inv = new THREE.Matrix4(); cam.getWorldDirection(f);
    this.lights.forEach((l, i) => {
      l.intensity = this.main.intensity; l.color.copy(this.main.color);
      const a = i ? SPLITS[i - 1] : 0, b = SPLITS[i], tan = Math.tan(cam.fov * Math.PI / 360), wide = Math.hypot(b * tan, b * tan * cam.aspect), r = Math.ceil(Math.hypot((b - a) / 2, wide) / 50) * 50, c = cam.position.clone().addScaledVector(f, (a + b) / 2);
      // Move in whole shadow-map pixels, or edges crawl as the camera moves.
      m.lookAt(this.dir, new THREE.Vector3(), up); inv.copy(m).invert(); const px = 2 * r / l.shadow.mapSize.x; c.applyMatrix4(inv); c.x = Math.round(c.x / px) * px; c.y = Math.round(c.y / px) * px; c.applyMatrix4(m);
      l.target.position.copy(c); l.position.copy(c).addScaledVector(this.dir, 13000); const s = l.shadow.camera; if (s.right !== r) { s.left = s.bottom = -r; s.right = s.top = r; s.updateProjectionMatrix(); }
    });
  }
};

// ------------------------------------------------------------ world surface: parallax, bumps, puddles
FX.worldVertex = '\nvarying vec3 wp;varying vec3 wn;';
FX.worldHead = `
uniform sampler2D tex, side, texFine, sideFine, fxReflect, fxRipple; uniform float fxWet, fxReflectOn, fxTime; uniform vec2 fxRes; uniform vec3 fxRippleAt; varying vec3 wp; varying vec3 wn;
vec3 fxN; float fxPool; vec2 fxSlope;
float fxH(sampler2D t, vec2 p) { return texture2D(t, p).r; }
/* Walks the view ray down through the height map, so seams and windows are really recessed. */
vec2 fxParallax(sampler2D t, vec2 p, vec3 v, float depth) {
  depth *= smoothstep(.04, .45, v.z); float n = 16.; vec2 stepUv = -v.xy / max(v.z, .22) * depth / n; float layer = 1., h = fxH(t, p) * 1.3, before = h;
  for (int i = 0; i < 16; i++) { if (h >= layer) break; before = h; p += stepUv; layer -= 1. / n; h = fxH(t, p) * 1.3; }
  float a = h - layer, b = before - layer - 1. / n; return p - stepUv * clamp(a / (a - b + 1e-4), 0., 1.);
}`;
FX.worldColour = `
vec3 u = wp / 800., a = abs(wn); vec3 T = a.x > .5 ? vec3(0., 0., 1.) : vec3(1., 0., 0.), B = a.y > .5 ? vec3(0., 0., 1.) : vec3(0., 1., 0.);
vec2 p = a.y > .5 ? u.xz : (a.x > .5 ? u.zy : u.xy);
#ifdef FX_PLINTH
if (a.y < .5 && wp.y > 0. && wp.y < 200.) p.y = (175. + wp.y * .35) / 800.;      // no windows along the ground
#endif
vec3 toEye = cameraPosition - wp; float far = length(toEye); toEye /= far; bool flat_ = a.y > .5;
float near = 1. - smoothstep(1500., 2600., far); fxPool = 0.; fxSlope = vec2(0.);
if (near > 0.) { vec3 v = vec3(dot(toEye, T), dot(toEye, B), abs(dot(toEye, wn))); p = flat_ ? fxParallax(tex, p, v, .006 * near) : fxParallax(side, p, v, .014 * near); }
vec3 g = flat_ ? texture2D(tex, p).rgb : texture2D(side, p).rgb;
float fine = (flat_ ? texture2D(texFine, p * 4.).r : texture2D(sideFine, p * 4. + .37).r) / max(.04, flat_ ? textureLod(texFine, vec2(.5), 12.).r : textureLod(sideFine, vec2(.5), 12.).r); g *= mix(1., .4 + .6 * min(fine, 2.), near);
diffuseColor.rgb *= g * 2.3; if (!flat_) diffuseColor.rgb *= mix(.55, 1., smoothstep(0., 320., abs(wp.y)));
{ float e = 1.5 / 1024.; float c = flat_ ? fxH(tex, p) : fxH(side, p), dx = (flat_ ? fxH(tex, p + vec2(e, 0.)) : fxH(side, p + vec2(e, 0.))) - c, dy = (flat_ ? fxH(tex, p + vec2(0., e)) : fxH(side, p + vec2(0., e))) - c; vec2 q4 = p * 4. + (flat_ ? 0. : .37); float c4 = flat_ ? fxH(texFine, q4) : fxH(sideFine, q4); dx += .5 * ((flat_ ? fxH(texFine, q4 + vec2(e, 0.)) : fxH(sideFine, q4 + vec2(e, 0.))) - c4); dy += .5 * ((flat_ ? fxH(texFine, q4 + vec2(0., e)) : fxH(sideFine, q4 + vec2(0., e))) - c4); fxN = normalize(wn - (T * dx + B * dy) * 2.6 * near); }
#ifdef FX_FLOOR
if (flat_ && wn.y * wp.y > -1. && abs(wp.y) < 1.) {
  float low = texture2D(tex, u.xz * .17 + .21).r * .7 + texture2D(tex, u.xz * .06).r * .5; low = low * 2. - .375; fxPool = smoothstep(1. - fxWet, 1.06 - fxWet, 1.32 - low - g.r * .28);
  vec2 q = (wp.xz - fxRippleAt.xy) / fxRippleAt.z + .5; if (q.x > .01 && q.x < .99 && q.y > .01 && q.y < .99) { float d = 1. / 256.; fxSlope = vec2(texture2D(fxRipple, q + vec2(d, 0.)).r - texture2D(fxRipple, q - vec2(d, 0.)).r, texture2D(fxRipple, q + vec2(0., d)).r - texture2D(fxRipple, q - vec2(0., d)).r); }
  fxN = normalize(mix(fxN, vec3(-fxSlope.x * 2., 1., -fxSlope.y * 2.), fxPool)); diffuseColor.rgb *= mix(1., .3, fxPool);
}
#endif`;
FX.worldOut = `
#ifdef FX_FLOOR
if (fxPool > 0.) {
  vec3 e = normalize(cameraPosition - wp); float f = .06 + .94 * pow(1. - clamp(abs(e.y), 0., 1.), 4.); vec2 s = gl_FragCoord.xy / fxRes + fxSlope * .16;
  vec3 r = fxReflectOn > .5 ? texture2D(fxReflect, clamp(s, .002, .998)).rgb : fogColor * .8; outgoingLight = mix(outgoingLight, r, clamp(f * 1.5, 0., .9) * fxPool); outgoingLight += vec3(.75, .88, 1.) * pow(clamp(length(fxSlope) * 3., 0., 1.), 2.) * .06 * fxPool;
}
#endif
#include <opaque_fragment>`;
FX.worldNormal = '#include <normal_fragment_begin>\nnormal = normalize((viewMatrix * vec4(fxN, 0.)).xyz);';

// ------------------------------------------------------------ clearcoat with metal flakes
FX.flakes = () => FX._flakes ||= (() => {
  const n = 256, d = new Uint8Array(n * n * 4), rnd = (() => { let s = 7; return () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296; })(), seeds = Array.from({ length: 5000 }, () => [rnd() * n, rnd() * n, (rnd() - .5) * .75, (rnd() - .5) * .75, 1 + rnd() * 1.6]);
  for (let i = 0; i < n * n; i++) d.set([128, 128, 255, 255], i * 4);
  for (const [x, y, a, b, r] of seeds) for (let j = -2; j <= 2; j++) for (let i = -2; i <= 2; i++) if (i * i + j * j <= r * r) d.set([128 + a * 127, 128 + b * 127, 220, 255], (((y + j | 0) + n) % n * n + ((x + i | 0) + n) % n) * 4);
  const t = new THREE.DataTexture(d, n, n); t.wrapS = t.wrapT = THREE.RepeatWrapping; t.repeat.set(3, 3); t.magFilter = THREE.LinearFilter; t.minFilter = THREE.LinearMipmapLinearFilter; t.generateMipmaps = true; t.needsUpdate = true; return t;
})();
FX.paint = (grey, map) => new THREE.MeshPhysicalMaterial({ map, color: new THREE.Color(grey, grey * 1.02, grey * 1.06), metalness: .72, roughness: .42, normalMap: FX.flakes(), normalScale: new THREE.Vector2(.55, .55), clearcoat: 1, clearcoatRoughness: .07, envMapIntensity: 1.3 });

// ------------------------------------------------------------ leaves that glow when a lamp is behind them
FX.leaf = () => {
  const m = new THREE.MeshLambertMaterial({ color: new THREE.Color(.12, .14, .145), side: THREE.DoubleSide });
  m.onBeforeCompile = s => {
    s.uniforms.fxLamp = FX.u.fxLamp; s.uniforms.fxLampPower = FX.u.fxLampPower;
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 lp;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvec4 lq=vec4(transformed,1.);\n#ifdef USE_INSTANCING\nlq=instanceMatrix*lq;\n#endif\nlp=(modelMatrix*lq).xyz;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 lp;uniform vec3 fxLamp;uniform float fxLampPower;')
      .replace('#include <opaque_fragment>', 'vec3 ld=fxLamp-lp;float ll=length(ld);ld/=ll;vec3 le=normalize(cameraPosition-lp),ln=normalize(inverseTransformDirection(vNormal,viewMatrix));ln*=sign(dot(ln,le)+1e-4);float through=1.6*clamp(-dot(ld,ln),0.,1.)+2.5*pow(clamp(dot(normalize(ld+ln*.3),-le),0.,1.),4.);\noutgoingLight+=vec3(.3,.36,.36)*through*fxLampPower*.55/(ll+60.);\n#include <opaque_fragment>');
  };
  return m;
};

// ------------------------------------------------------------ the renderer
FX.Pipeline = class {
  constructor(gl, scene, cam, sun) {
    Object.assign(this, { gl, scene, cam, sun, size: new THREE.Vector2(), quad: new THREE.Mesh(new THREE.PlaneGeometry(2, 2)), flat: new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1), stage: new THREE.Scene(), haze: [], smoke: [], drops: [], centre: new THREE.Vector2(), clip: new THREE.Plane(new THREE.Vector3(0, -1, 0), -.5), frame: 0, last: new Map(), envAt: null });
    this.quad.frustumCulled = false; this.stage.add(this.quad);
    const pass = (uniforms, fragmentShader, more) => new THREE.ShaderMaterial({ uniforms, fragmentShader, vertexShader: 'varying vec2 v;void main(){v=uv;gl_Position=vec4(position.xy,0.,1.);}', depthTest: false, depthWrite: false, ...more });
    const half = { type: THREE.HalfFloatType, minFilter: THREE.LinearFilter, magFilter: THREE.LinearFilter, depthBuffer: false };
    // Water: a height field that follows the player. Red is height, green is the height one step ago.
    this.pond = [0, 1].map(() => new THREE.WebGLRenderTarget(256, 256, half)); this.wave = pass({ was: { value: null }, move: { value: new THREE.Vector2() }, drop: { value: Array.from({ length: 8 }, () => new THREE.Vector4(-9, 0, 0, 0)) } }, `
varying vec2 v; uniform sampler2D was; uniform vec2 move; uniform vec4 drop[8];
void main() { vec2 p = v + move; float d = 1. / 256.; vec2 c = texture2D(was, p).rg;
float n = texture2D(was, p + vec2(d, 0.)).r + texture2D(was, p - vec2(d, 0.)).r + texture2D(was, p + vec2(0., d)).r + texture2D(was, p - vec2(0., d)).r;
float h = (n * .5 - c.g) * .982; for (int i = 0; i < 8; i++) { float r = distance(v, drop[i].xy); h -= drop[i].w * (1. - smoothstep(0., drop[i].z, r)); }
vec2 edge = smoothstep(vec2(0.), vec2(.05), p) * smoothstep(vec2(0.), vec2(.05), 1. - p); gl_FragColor = vec4(clamp(h, -1., 1.) * edge.x * edge.y, c.r, 0., 1.); }`);
    // Which way each moving thing crossed the screen since the last frame.
    this.speed = new THREE.ShaderMaterial({ uniforms: { was: { value: new THREE.Matrix4() }, view: { value: new THREE.Matrix4() }, depth: { value: null }, res: { value: new THREE.Vector2() } },
      vertexShader: 'uniform mat4 was, view; varying vec4 a, b; void main(){ a = view * modelMatrix * vec4(position, 1.); b = view * was * vec4(position, 1.); gl_Position = a; }',
      fragmentShader: 'varying vec4 a, b; uniform sampler2D depth; uniform vec2 res; void main(){ if (texture2D(depth, gl_FragCoord.xy / res).r < gl_FragCoord.z - .00002) discard; gl_FragColor = vec4((a.xy / a.w - b.xy / b.w) * .5, 0., 1.); }' });
    // Light shafts and smoke, marched through the air at reduced size.
    const V4 = n => Array.from({ length: n }, () => new THREE.Vector4());
    this.air = pass({ depth: { value: null }, back: { value: new THREE.Matrix4() }, eye: { value: new THREE.Vector3() }, map: { value: null }, sunView: { value: new THREE.Matrix4() }, sunDir: { value: sun.dir }, shaft: { value: 0 }, puff: { value: V4(6) }, kind: { value: V4(6) }, lamp: { value: V4(4) }, t: { value: 0 }, steps: { value: 1 } }, `
#include <packing>
varying vec2 v; uniform sampler2D depth, map; uniform mat4 back, sunView; uniform vec3 eye, sunDir; uniform float shaft, t; uniform vec4 puff[6], kind[6], lamp[4];
float hash(vec3 p) { p = fract(p * .3183099 + .1); p *= 17.; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(vec3 x) { vec3 i = floor(x), f = fract(x); f = f * f * (3. - 2. * f); return mix(mix(mix(hash(i), hash(i + vec3(1,0,0)), f.x), mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y), mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x), mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z); }
float lit(vec3 p) { vec4 s = sunView * vec4(p, 1.); vec3 c = s.xyz / s.w; if (c.x < 0. || c.x > 1. || c.y < 0. || c.y > 1.) return .5; return step(c.z - .002, unpackRGBAToDepth(texture2D(map, c.xy))); }
void main() {
  float z = texture2D(depth, v).r; vec4 q = back * vec4(v * 2. - 1., z * 2. - 1., 1.); vec3 end = q.xyz / q.w, ray = end - eye; float L = min(length(ray), 6500.); ray = normalize(ray);
  float n = ${'STEPS'}.; float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715))) + t * 7.); float seg = L / n, through = 1.; vec3 glow = vec3(0.);
  float facing = .55 + 1.3 * pow(clamp(dot(ray, sunDir), 0., 1.), 5.);
  for (float i = 0.; i < n; i++) {
    vec3 p = eye + ray * (i + jitter) * seg; float sun = shaft > 0. ? lit(p) : 0., dust = .7 + .6 * noise(p * .0035 + vec3(0., -t * .05, t * .04));
    glow += through * vec3(.82, .92, 1.) * sun * dust * facing * shaft * seg * smoothstep(-400., 200., p.y);
    float d = 0.;
    for (int k = 0; k < 6; k++) { if (puff[k].w <= 0.) continue; vec3 o = p - puff[k].xyz; float R = kind[k].x;
      if (kind[k].y < .5) { float h = o.y / 420.; if (h < 0. || h > 1.) continue; vec2 sway = vec2(sin(h * 5. - t * .9), cos(h * 4. - t * .7)) * 34. * h; float r = length(o.xz - sway) / (R + 74. * h); if (r < 1.) d += puff[k].w * (1. - r) * (1. - h) * smoothstep(0., .05, h) * smoothstep(.28, .75, noise(vec3(o.xz * .035, o.y * .02 - t * 1.6)) * .65 + noise(p * .075 - vec3(0., t * 3., 0.)) * .4); }
      else { float r = length(o) / R; if (r < 1.) d += puff[k].w * (1. - r) * smoothstep(.3, .75, noise(o * .016 + t * .25) * .65 + noise(o * .045 - t * .2) * .45); } }
    if (d > 0.) { float take = 1. - exp(-d * seg * .012); vec3 c = vec3(.085, .1, .12) + sun * vec3(.17, .2, .24); for (int k = 0; k < 4; k++) { float r = distance(p, lamp[k].xyz); c += vec3(.72, .87, 1.) * lamp[k].w * .00028 * 90. / (r + 90.); } glow += through * take * c; through *= 1. - take; }
  }
  gl_FragColor = vec4(glow, through);
}`.replace('STEPS', '22'));
    this.finish = pass({ image: { value: null }, depth: { value: null }, air: { value: null }, flow: { value: null }, heat: { value: V4(4) }, t: { value: 0 }, blur: { value: 0 }, res: { value: new THREE.Vector2() }, near: { value: cam.near }, far: { value: cam.far } }, `
#include <common>
varying vec2 v; uniform sampler2D image, depth, air, flow; uniform vec4 heat[4]; uniform float t, blur, near, far; uniform vec2 res;
float zAt(vec2 p) { float z = texture2D(depth, p).r * 2. - 1.; return 2. * near * far / (far + near - z * (far - near)); }
void main() {
  vec2 p = v; float z = zAt(v), wide = res.x / res.y;
  for (int i = 0; i < 4; i++) { if (heat[i].w <= 0.) continue; vec2 o = (v - heat[i].xy) * vec2(wide, 1.); float size = heat[i].w, up = o.y / size; float m = (1. - smoothstep(.15, 1., length(vec2(o.x / size * 1.5, up * .55 - .3)))) * step(heat[i].z, z + 30.);
    p += m * vec2(sin(v.y * 95. - t * 9. + 2. * sin(v.x * 47. + t * 3.)) + .5 * sin(v.y * 171. + v.x * 60. - t * 13.), cos(v.x * 88. + v.y * 63. - t * 8.) * .7) * .0015; }
  vec3 c = texture2D(image, p).rgb;
  if (blur > 0.) { vec2 f = vec2(0.); for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { vec2 s = texture2D(flow, v + vec2(float(x), float(y)) * 5. / res).xy; if (dot(s, s) > dot(f, f)) f = s; }
    float L = length(f); if (L > .0012) { f *= min(1., .05 / L) * blur; vec3 sum = c; for (float i = 1.; i < 9.; i++) sum += texture2D(image, p + f * (i / 8. - .5)).rgb; c = sum / 9.; } }
  vec4 a = vec4(0.); float w = 0.; for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { vec2 s = v + vec2(float(x), float(y)) * 3. / res; float k = 1. / (1. + abs(zAt(s) - z) * .01); a += texture2D(air, s) * k; w += k; } a /= w;
  gl_FragColor = vec4(c * a.a + a.rgb, 1.);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
}`, { toneMapped: true });
  }
  resize() {
    this.gl.getDrawingBufferSize(this.size); const w = Math.max(2, this.size.x), h = Math.max(2, this.size.y), T = THREE; if (this.main && this.main.width === w && this.main.height === h && this.made === FX.level) return; this.made = FX.level;
    [this.main, this.mirror, this.flow, this.airTo].forEach(r => { r?.depthTexture?.dispose(); r?.dispose(); });
    const f = { type: T.HalfFloatType, minFilter: T.LinearFilter, magFilter: T.LinearFilter };
    this.main = new T.WebGLRenderTarget(w, h, { ...f, samples: 4 }); this.main.depthTexture = new T.DepthTexture(w, h, T.UnsignedIntType);
    this.mirror = new T.WebGLRenderTarget(w >> 1 || 1, h >> 1 || 1, { ...f, samples: 4 }); this.flow = new T.WebGLRenderTarget(w >> 1 || 1, h >> 1 || 1, f); this.airTo = new T.WebGLRenderTarget(w / 3 | 0 || 1, h / 3 | 0 || 1, { ...f, depthBuffer: false });
    FX.u.fxRes.value.set(w, h); FX.u.fxReflect.value = this.mirror.texture;
  }
  run(material, to) { this.quad.material = material; this.gl.setRenderTarget(to); this.gl.render(this.stage, this.flat); }
  /** A drip, a footstep or a blast disturbs the water. Point in three.js axes, radius in cm. */
  splash(p, radius, power) { if (this.drops.length < 8) this.drops.push([p.x, p.z, radius, power]); }
  water(player) {
    const size = 1800, u = this.wave.uniforms, px = size / 256, c = [Math.round(player.x / px) * px, Math.round(player.z / px) * px];
    u.move.value.set((c[0] - this.centre.x) / size, (c[1] - this.centre.y) / size); if (Math.abs(u.move.value.x) > 1 || Math.abs(u.move.value.y) > 1) u.move.value.set(9, 9); this.centre.set(...c);
    for (let k = 0; k < 2; k++) {
      u.drop.value.forEach((d, i) => { const s = !k && this.drops[i]; s ? d.set((s[0] - c[0]) / size + .5, (s[1] - c[1]) / size + .5, s[2] / size, s[3]) : d.set(-9, 0, 1, 0); });
      u.was.value = this.pond[0].texture; this.run(this.wave, this.pond[1]); this.pond.reverse(); u.move.value.set(0, 0);
    }
    this.drops.length = 0; FX.u.fxRipple.value = this.pond[0].texture; FX.u.fxRippleAt.value.set(c[0], c[1], size);
  }
  /** Draws the scene upside down under the floor: exactly what a puddle shows. */
  reflect(hidden) {
    const { gl, scene, cam } = this, auto = gl.shadowMap.autoUpdate; FX.u.fxReflectOn.value = 0; FX.u.fxReflect.value = null; hidden.forEach(o => { o.visible = false; }); gl.shadowMap.autoUpdate = false;
    scene.scale.y = -1; gl.clippingPlanes = [this.clip]; gl.setRenderTarget(this.mirror); gl.render(scene, cam); gl.clippingPlanes = []; scene.scale.y = 1; scene.updateMatrixWorld(true);
    gl.shadowMap.autoUpdate = auto; hidden.forEach(o => { o.visible = true; }); FX.u.fxReflect.value = this.mirror.texture; FX.u.fxReflectOn.value = 1;
  }
  /** What the clearcoat reflects. Redrawn when the player has moved on, not every frame. */
  surroundings(at, force) {
    if (!force && this.envAt && this.envAt.distanceTo(at) < 1400) return; this.envAt = at.clone();
    this.pm ||= new THREE.PMREMGenerator(this.gl); const cube = this.cube ||= new THREE.CubeCamera(20, 30000, new THREE.WebGLCubeRenderTarget(64, { type: THREE.HalfFloatType })), auto = this.gl.shadowMap.autoUpdate; this.gl.shadowMap.autoUpdate = false;
    cube.position.copy(at); cube.position.y += 220; cube.update(this.gl, this.scene); this.gl.shadowMap.autoUpdate = auto; this.env?.dispose(); this.env = this.pm.fromCubemap(cube.renderTarget.texture); return this.env.texture;
  }
  motion(movers) {
    const { gl, cam, speed } = this, view = this.view ||= new THREE.Matrix4(), seen = new Map(), show = this.moving ||= new THREE.Scene(); show.matrixWorldAutoUpdate = false;
    view.multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse); speed.uniforms.view.value.copy(view); speed.uniforms.depth.value = this.main.depthTexture; speed.uniforms.res.value.set(this.flow.width, this.flow.height);
    const clear = gl.getClearColor(new THREE.Color()), alpha = gl.getClearAlpha(); gl.setClearColor(0, 0); gl.setRenderTarget(this.flow); gl.clear(); const auto = gl.autoClear; gl.autoClear = false; let n = 0;
    for (const root of movers) root.traverseVisible(o => {
      if (!o.isMesh) return; const m = o.matrixWorld.clone(), was = this.last.get(o); seen.set(o, m); if (!was) return;
      const c = this.ghosts ||= []; const g = c[n] ||= new THREE.Mesh(o.geometry, speed); g.geometry = o.geometry; g.matrixAutoUpdate = false; g.matrixWorld.copy(m); g.userData.was = was; g.frustumCulled = false; g.visible = true; g.onBeforeRender = () => { speed.uniforms.was.value.copy(g.userData.was); speed.uniformsNeedUpdate = true; }; if (!g.parent) show.add(g); n++;
    });
    (this.ghosts || []).forEach((g, i) => { if (i >= n) g.visible = false; }); gl.render(show, cam); gl.autoClear = auto; gl.setClearColor(clear, alpha); this.last = seen;
  }
  render({ dt, player, hidden, movers, lamps, shaft }) {
    const { gl, scene, cam, air, finish } = this; this.resize(); this.time = (this.time || 0) + dt; FX.u.fxTime.value = this.time; this.sun.update(cam); scene.updateMatrixWorld(); cam.updateMatrixWorld();
    this.water(player); if (FX.level > 1) this.reflect(hidden); else FX.u.fxReflectOn.value = 0;
    gl.setRenderTarget(this.main); gl.render(scene, cam); if (FX.level > 1) this.motion(movers);
    const a = air.uniforms, l = this.sun.lights[1]; a.depth.value = this.main.depthTexture; a.back.value.multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse).invert(); a.eye.value.copy(cam.position); a.map.value = l.shadow.map?.texture || null; a.sunView.value.copy(l.shadow.matrix); a.t.value = this.time % 1000; a.shaft.value = l.shadow.map ? shaft : 0;
    a.puff.value.forEach((p, i) => { const s = this.smoke[i]; s ? (p.set(s.p.x, s.p.y, s.p.z, s.d), a.kind.value[i].set(s.r, s.ball ? 1 : 0, 0, 0)) : p.setScalar(0); }); a.lamp.value.forEach((p, i) => { const s = lamps[i]; s ? p.set(s.position.x, s.position.y, s.position.z, s.intensity) : p.setScalar(0); });
    this.run(air, this.airTo);
    const f = finish.uniforms, q = new THREE.Vector3(); f.image.value = this.main.texture; f.depth.value = this.main.depthTexture; f.air.value = this.airTo.texture; f.flow.value = this.flow.texture; f.t.value = this.time % 1000; f.blur.value = FX.level > 1 ? 1 : 0; f.res.value.copy(this.size);
    f.heat.value.forEach((h, i) => { const s = this.haze[i]; if (!s) return h.setScalar(0); q.copy(s.p).applyMatrix4(cam.matrixWorldInverse); const d = -q.z; if (d < 30) return h.setScalar(0); q.copy(s.p).project(cam); h.set(q.x * .5 + .5, q.y * .5 + .5, d, s.r / d / Math.tan(cam.fov * Math.PI / 360) * .5); });
    this.run(finish, null);
  }
};
