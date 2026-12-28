// The City itself: tile grid, drawing, shifting walls, GBE damage, figures and sound.
// Positions use the Unreal version's axes and centimetres: x forward, y right, z up.
// toThree() turns them into three.js axes for drawing.
'use strict';
const TILE = 400, COLS = ACTS[0].map[0].length, MID = COLS >> 1, HALF = COLS * TILE / 2, DOOR = 420, GATE = 900, COVER = 150;
// The vents, and each act's hazard: seconds of calm, of warning and of hazard, and how long it takes to rise and fall. Same numbers as CityGenerator.cpp.
const VENT = { period: 7, warn: 1.3, fires: 5.6, jets: 36 }, GUST = 270, HAZARDS = { Wind: [14, 3, 5, .6, 'gust'], Tide: [26, 5, 16, 3, 'tide'], Dark: [18, 2.5, 11, .8, 'down'] };
const FACES = ['plate', 'door', 'pipes', 'duct', 'ribs', 'conduit'], HIGHS = ['frames', 'slots', 'louvres', 'ledge', 'mains', 'boxes'];      // the pieces in Tools/Blender/city.py
const V = (x = 0, y = 0, z = 0) => ({ x, y, z });
const add = (a, b, s = 1) => V(a.x + b.x * s, a.y + b.y * s, a.z + b.z * s);
const dist2 = (a, b) => Math.hypot(a.x - b.x, a.y - b.y);
const dist3 = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const mix = (a, b, t) => a + (b - a) * t;
const ease = (a, b, dt, speed) => a + (b - a) * clamp(dt * speed, 0, 1);
const rand = (a, b) => a + Math.random() * (b - a);
const toThree = p => new THREE.Vector3(p.y, p.z, -p.x);
const D2R = Math.PI / 180;
/** The power drops. The numbers match CityGenerator.h. */
const DROP = { calm: 95, warn: 1.6, on: 16 };
function seeded(s) { return () => { s = (s * 1664525 + 1013904223) >>> 0; return s / 4294967296; }; }

// ------------------------------------------------------------ materials
const Tex = {};
for (const k in TEXTURES) {
  const t = Tex[k] = new THREE.TextureLoader().load(TEXTURES[k]);
  t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4;
}
/** Projects the concrete texture from three sides, so blocks of any size line up. */
function worldMaterial(walls, skin = false) {      // skin: pieces that are turned to face the street and carry their own shade
  const m = new THREE.MeshLambertMaterial({ color: 0xffffff }), facing = skin ? 'wn=normalize(mat3(instanceMatrix)*normal);' : 'wn=normal;'; if (skin) shaded(m);
  if (FX.level) {
    m.defines = { FX_FLOOR: 1 }; if (walls === 'panel') m.defines.FX_PLINTH = 1;
    m.onBeforeCompile = s => {
      Object.assign(s.uniforms, FX.u, { tex: { value: Tex.concrete }, side: { value: Tex[walls] }, texFine: { value: Tex.concreteScan || Tex.grain }, sideFine: { value: Tex[walls + 'Scan'] || Tex.grain } });
      s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>' + FX.worldVertex).replace('#include <begin_vertex>', '#include <begin_vertex>\nvec4 q=vec4(transformed,1.);\n#ifdef USE_INSTANCING\nq=instanceMatrix*q;\n#endif\nwp=(modelMatrix*q).xyz;' + facing);
      s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>' + FX.worldHead).replace('#include <map_fragment>', FX.worldColour).replace('#include <normal_fragment_begin>', FX.worldNormal).replace('#include <opaque_fragment>', FX.worldOut);
    };
    m.customProgramCacheKey = () => 'fx' + walls + skin; return m;
  }
  m.customProgramCacheKey = () => 'plain' + walls + skin; const plinth = walls === 'panel' ? 'if(a.y<.5&&wp.y>0.&&wp.y<200.)u.y=(175.+wp.y*.35)/800.;' : '';
  m.onBeforeCompile = s => {
    s.uniforms.tex = { value: Tex.concrete }; s.uniforms.side = { value: Tex[walls] };
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 wp;varying vec3 wn;')
      .replace('#include <begin_vertex>', '#include <begin_vertex>\nvec4 q=vec4(transformed,1.);\n#ifdef USE_INSTANCING\nq=instanceMatrix*q;\n#endif\nwp=(modelMatrix*q).xyz;' + facing);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nuniform sampler2D tex;uniform sampler2D side;varying vec3 wp;varying vec3 wn;')
      .replace('#include <map_fragment>', `vec3 u=wp/800.;vec3 a=abs(wn);${plinth}
vec3 g=a.y>.5?texture2D(tex,u.xz).rgb:(a.x>.5?texture2D(side,u.zy).rgb:texture2D(side,u.xy).rgb);
diffuseColor.rgb*=g*2.3;
if(a.y<.5)diffuseColor.rgb*=mix(.55,1.,smoothstep(0.,320.,abs(wp.y)));`);
  };
  return m;
}
/** Fire from the floor vents: tongues that climb, split and thin out, on a sheet that turns to face the camera. */
const flameMat = () => new THREE.ShaderMaterial({
  uniforms: { time: { value: 0 } }, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false, side: THREE.DoubleSide,
  vertexShader: `varying vec2 f; varying float seed;
void main() { vec3 at = (modelMatrix * instanceMatrix * vec4(0., 0., 0., 1.)).xyz, to = cameraPosition - at; vec3 side = normalize(vec3(to.z, 0., -to.x));
  f = uv; seed = fract(dot(at.xz, vec2(.0137, .0071))) * 40.; gl_Position = projectionMatrix * viewMatrix * vec4(at + side * position.x * instanceMatrix[0][0] + vec3(0., position.y * instanceMatrix[1][1], 0.), 1.); }`,
  fragmentShader: `uniform float time; varying vec2 f; varying float seed;
float h(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float n(vec2 p) { vec2 i = floor(p), q = fract(p); q = q * q * (3. - 2. * q); return mix(mix(h(i), h(i + vec2(1., 0.)), q.x), mix(h(i + vec2(0., 1.)), h(i + 1.), q.x), q.y); }
void main() {
  float t = mod(time, 300.), y = f.y; vec2 p = vec2(f.x * 4. + seed, y * 5. - t * 3.4); float a = n(p) * .6 + n(p * 2.3 + 7.) * .4;
  float x = (f.x - .5) * 2. + (a - .5) * 1.1 * y, wide = mix(.5, .16, y) + .12 * sin(y * 9. - t * 11. + seed);
  float body = smoothstep(wide + .3, wide * .3, abs(x)) * smoothstep(1., .35, y + a * .55) * smoothstep(0., .05, y);
  float core = body * body * smoothstep(.75, .1, y); gl_FragColor = vec4((vec3(.27, .3, .33) * body * smoothstep(.2, .75, a) + vec3(.2, .21, .21) * core * smoothstep(.3, .7, a)) * .8, 1.);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
}` });
const bumps = (t, n) => FX.level ? { bumpMap: t, bumpScale: n } : {};
const clothMat = grey => new THREE.MeshLambertMaterial({ map: Tex.cloth, ...bumps(Tex.cloth, 2.2), color: new THREE.Color(grey, grey * 1.02, grey * 1.06) });
const metalMat = grey => new THREE.MeshPhongMaterial({ map: Tex.metal, ...bumps(Tex.metal, 1.6), color: new THREE.Color(grey, grey * 1.02, grey * 1.06), specular: 0x4a5056, shininess: 34 });
/** Machine armour: clearcoat paint with metal flakes at high detail. */
const armourMat = grey => FX.level ? FX.paint(grey, Tex.metal) : metalMat(grey);
const skinMat = () => new THREE.MeshPhongMaterial({ color: new THREE.Color(.3, .304, .312), specular: 0x23262a, shininess: 16 });
const plainMat = grey => new THREE.MeshLambertMaterial({ color: new THREE.Color(grey, grey * 1.01, grey * 1.03) });
const glowMat = new THREE.MeshBasicMaterial({ color: 0xffffff, fog: false });

/** For Blender parts: takes the shade stored on their points. */
var shaded = m => { m.vertexColors = true; m.color.multiplyScalar(1.25); return m; };
/** Unpacks a Blender part from models.js. Each is built once and shared. */
const Parts = {};
function part(name) {
  if (Parts[name]) return Parts[name];
  const m = MODELS.parts[name], raw = s => Uint8Array.from(atob(s), c => c.charCodeAt(0)).buffer, g = new THREE.BufferGeometry();
  const p = Float32Array.from(new Int16Array(raw(m.p)), v => v / 32767 * m.s), n = Float32Array.from(new Int8Array(raw(m.n)), v => v / 127), u = Float32Array.from(new Int16Array(raw(m.t)), v => v / 1024);
  g.setAttribute('position', new THREE.BufferAttribute(p, 3)); g.setAttribute('normal', new THREE.BufferAttribute(n, 3)); g.setAttribute('uv', new THREE.BufferAttribute(u, 2));
  const shade = m.c ? new Uint8Array(raw(m.c)) : null, c = new Uint8Array(p.length).fill(204); if (shade) shade.forEach((v, i) => c.fill(v, i * 3, i * 3 + 3)); g.setAttribute('color', new THREE.BufferAttribute(c, 3, true));      // dark creases and worn edges, .8 is plain
  g.setIndex(new THREE.BufferAttribute(new Uint16Array(raw(m.i)), 1)); return Parts[name] = g;
}

const SHAPES = {
  cube: new THREE.BoxGeometry(1, 1, 1), cyl: new THREE.CylinderGeometry(.5, .5, 1, 10),
  cone: new THREE.ConeGeometry(.5, 1, 10), ball: new THREE.SphereGeometry(.5, 12, 8),
};
const turn = (pitch, yaw, roll) => new THREE.Euler(pitch * D2R, -yaw * D2R, -roll * D2R, 'YXZ');

// ------------------------------------------------------------ jointed bodies
class Joint {
  constructor(parent, x = 0, y = 0, z = 0) {
    this.node = new THREE.Object3D(); this.node.rotation.order = 'YXZ';
    this.at(x, y, z);
    if (parent) parent.node.add(this.node);
  }
  at(x, y, z) { this.node.position.set(y, z, -x); return this; }
  turn(pitch = 0, yaw = 0, roll = 0) { this.node.rotation.set(pitch * D2R, -yaw * D2R, -roll * D2R, 'YXZ'); return this; }
  /** Hangs a Blender part on this joint. */
  wear(name, mat) { const m = new THREE.Mesh(part(name), mat); m.castShadow = m.receiveShadow = true; this.node.add(m); return this; }
}

// ------------------------------------------------------------ motion capture
// Each move in moves.js is a list of poses: a turn (x, y, z, w) for every joint, and the height of the hips. The turns use the game's axes.
const BONES = 15, CHAIN = ['pelvis', 'spine', 'head', 'arm0', 'el0', 'hand0', 'hip0', 'knee0', 'foot0', 'arm1', 'el1', 'hand1', 'hip1', 'knee1', 'foot1'], UPPER = [0, .7, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0];
const newPose = () => { const q = new Float32Array(BONES * 4); for (let i = 3; i < q.length; i += 4) q[i] = 1; return { q, h: 93 }; };
const qMul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
const qInv = a => [-a[0], -a[1], -a[2], a[3]];
/** The turn that Unreal's FRotator(pitch, yaw, roll) makes. */
const qTurn = (pitch, yaw = 0, roll = 0) => { const p = pitch * D2R / 2, y = yaw * D2R / 2, r = roll * D2R / 2, sp = Math.sin(p), cp = Math.cos(p), sy = Math.sin(y), cy = Math.cos(y), sr = Math.sin(r), cr = Math.cos(r); return [cr * sp * sy - sr * cp * cy, -cr * sp * cy - sr * cp * sy, cr * cp * sy - sr * sp * cy, cr * cp * cy + sr * sp * sy]; };
const At = (pose, i) => [pose.q[i * 4], pose.q[i * 4 + 1], pose.q[i * 4 + 2], pose.q[i * 4 + 3]];
/** Moves one joint of a pose part of the way to a turn. */
function lean1(pose, i, to, w) {
  const q = pose.q, k = i * 4, near = q[k] * to[0] + q[k + 1] * to[1] + q[k + 2] * to[2] + q[k + 3] * to[3] < 0 ? -w : w; let n = 0;
  for (let e = 0; e < 4; e++) { q[k + e] = q[k + e] * (1 - w) + to[e] * near; n += q[k + e] * q[k + e]; } n = 1 / Math.sqrt(n || 1); for (let e = 0; e < 4; e++) q[k + e] *= n;
}
/** Mixes a move into a pose. at runs from 0 to 1 over the move. mask gives each joint its own share. */
function mixIn(pose, name, at, w, mask) {
  if (w <= .001) return; const m = MOVES[name], n = m.height.length, f = m.loop ? (at % 1 + 1) % 1 * n : clamp(at, 0, 1) * (n - 1), a = Math.floor(f) % n, b = m.loop ? (a + 1) % n : Math.min(a + 1, n - 1), t = f - Math.floor(f);
  for (let i = 0; i < BONES; i++) {
    const share = w * (mask ? mask[i] : 1); if (share <= .001) continue; const p = (a * BONES + i) * 4, r = (b * BONES + i) * 4, s = m.q[p] * m.q[r] + m.q[p + 1] * m.q[r + 1] + m.q[p + 2] * m.q[r + 2] + m.q[p + 3] * m.q[r + 3] < 0 ? -t : t, to = [0, 1, 2, 3].map(e => m.q[p + e] * (1 - t) + m.q[r + e] * s), l = 1 / Math.hypot(...to); lean1(pose, i, to.map(v => v * l), share);
  }
  if (!mask) pose.h = mix(pose.h, mix(m.height[a], m.height[b], t), w);
}

/** Same body and animation as FCityFigure in the Unreal version. */
class Figure {
  constructor(body, cloth, scale = 1) {
    const armour = body === 'guardian' || body === 'hunter', mats = { cloth: clothMat(cloth), skin: skinMat(), metal: armour ? armourMat(cloth) : metalMat(.2), dark: plainMat(.05) }; for (const k in mats) shaded(mats[k]); for (const k of ['cloth', 'dark']) mats[k].side = THREE.DoubleSide;
    const parts = MODELS.bodies[body], dress = (joint, name, side = 0) => { for (const [mesh, surface] of parts[name] || []) if (!side || !/_[lr]$/.test(mesh) || mesh.endsWith(side < 0 ? '_l' : '_r')) joint.wear(mesh, mats[surface]); return joint; };
    const root = this.root = new Joint(null); root.node.scale.setScalar(scale); this.scale = scale;
    const pel = this.pelvis = dress(new Joint(root, 0, 0, 93), 'pelvis'), sp = this.spine = dress(new Joint(pel, 0, 0, 6), 'spine'); this.head = dress(new Joint(sp, 2, 0, 56), 'head');
    if (parts.coat) this.coat = dress(new Joint(pel, -6, 0, 4), 'coat');
    this.sh = []; this.el = []; this.hand = []; this.hip = []; this.knee = []; this.foot = [];
    for (const s of [-1, 1]) {
      const a = dress(new Joint(sp, 0, s * 21, 44), 'upperarm', s), h = dress(new Joint(pel, 0, s * 9, 0), 'thigh', s), e = dress(new Joint(a, 0, 0, -28), 'forearm', s), k = dress(new Joint(h, 0, 0, -44), 'shin', s);
      this.sh.push(a); this.hip.push(h); this.el.push(e); this.knee.push(k); this.hand.push(dress(new Joint(e, 0, 0, -26), 'hand', s)); this.foot.push(dress(new Joint(k, 0, 0, -41), 'foot', s));
    }
    this.joints = [pel, sp, this.head, this.sh[0], this.el[0], this.hand[0], this.hip[0], this.knee[0], this.foot[0], this.sh[1], this.el[1], this.hand[1], this.hip[1], this.knee[1], this.foot[1]];
    this.stalks = body === 'hunter'; this.pose = newPose(); this.phase = rand(0, 1); this.clock = rand(0, 20); this.pace = this.low = this.aim = this.air = this.fear = this.scared = 0; this.tail = this.sway = 0; this.act = null;
  }
  place(p, yaw) { this.root.node.position.copy(toThree(p)); this.root.node.rotation.y = -yaw * D2R; }
  /** Plays a move once over whatever the body is doing. stay holds its last pose. */
  play(name, { from = 0, to = 1, speed = 1, upper = false, stay = false, quick = .16 } = {}) { this.act = { name, t: from, from, to, speed, upper, stay, quick, w: 0 }; }
  stop() { this.act = null; }
  animate(speed, sneak, aim, aimPitch, air, dt) {
    this.clock += dt; this.pace = ease(this.pace, speed, dt, 9); this.low = ease(this.low, sneak, dt, 9); this.aim = ease(this.aim, aim, dt, 11); this.air = ease(this.air, air ? 1 : 0, dt, 9); this.fear = ease(this.fear, this.scared, dt, 3);
    const { low, pose } = this, pace = this.pace / this.scale, go = clamp(pace / 70, 0, 1), run = clamp((pace - 170) / 260, 0, 1), slow = this.stalks ? 'Stalk' : 'Walk';
    const stride = mix(mix(MOVES[slow].stride, MOVES.Run.stride, run), MOVES.Sneak.stride, low); this.phase = (this.phase + pace * dt / stride) % 1;
    mixIn(pose, 'Idle', this.clock / MOVES.Idle.seconds, 1); mixIn(pose, 'Scared', this.clock / MOVES.Scared.seconds, this.fear);
    mixIn(pose, slow, this.phase, go); mixIn(pose, 'Run', this.phase, go * run);
    mixIn(pose, 'Crouch', 0, low * (1 - go)); mixIn(pose, 'Sneak', this.phase, low * go);
    mixIn(pose, 'Run', .3, this.air * .85);
    this.tickAct(dt); this.point(this.aim, aimPitch); this.settle(dt, go, run);
  }
  tickAct(dt) {
    const a = this.act; if (!a) return; const m = MOVES[a.name], left = (a.to - a.t) * m.seconds / a.speed; a.t = Math.min(a.to, a.t + dt * a.speed / m.seconds);
    a.w = a.stay || left > .3 ? ease(a.w, 1, dt, 1 / a.quick * 1.6) : Math.min(a.w, left / .3); if (!a.stay && a.t >= a.to) { this.act = null; return; }
    mixIn(this.pose, a.name, a.t, a.w, a.upper ? UPPER : null);
  }
  /** Raises the weapon. The arms are set against the whole body, so leaning does not move the aim. */
  point(w, pitch) {
    if (w <= .001) return; const { pose } = this; lean1(pose, 1, qTurn(-4 + pitch * .25, -14), w * .6); lean1(pose, 2, qTurn(pitch * .5, 14), w * .7); const back = qInv(qMul(At(pose, 0), At(pose, 1)));
    lean1(pose, 9, qMul(back, qTurn(80 + pitch, -3)), w); lean1(pose, 10, qTurn(9), w); lean1(pose, 11, qTurn(0), w); lean1(pose, 3, qMul(back, qTurn(66 + pitch, 38)), w * .92); lean1(pose, 4, qTurn(34, 14), w * .92); lean1(pose, 5, qTurn(6), w);
  }
  /** Puts the pose on the joints and lets the coat follow. */
  settle(dt, go = 0, run = 0) {
    const { pose } = this, breath = Math.sin(this.clock * 1.7), q = pose.q;
    this.joints.forEach((j, i) => j.node.quaternion.set(-q[i * 4 + 1], -q[i * 4 + 2], q[i * 4], q[i * 4 + 3]));      // the game's axes to three.js axes
    const s = 1 + .008 * breath; this.spine.node.scale.set(1, 1, s); this.pelvis.at(0, 0, pose.h);
    if (this.coat) {      // cloth: pushed by the legs, dragged by speed, and always a little late
      const back = i => { const [x, y, z, w] = At(pose, i), fx = 2 * (x * z + w * y), fz = 1 - 2 * (x * x + y * y); return Math.atan2(fx, fz) / D2R; }, leg = Math.max(back(6), back(12)), body = back(0);
      const front = Math.min(back(6), back(12)), sat = clamp(-(front + 60) / 40, 0, 1), want = mix(-clamp(3 + leg * .75, 0, 48) - 5 * go - 20 * run - body * .5, -66, sat);
      const k = 60, d = 9; dt = Math.min(dt, .05); this.sway += ((want - this.tail) * k - this.sway * d) * dt; this.tail = clamp(this.tail + this.sway * dt, -100, 6); this.coat.turn(this.tail + 1.2 * Math.sin(this.clock * .9), 0, 1.6 * Math.sin(this.phase * 2 * Math.PI) * go);
    }
  }
  sit(dt) { this.clock += dt; mixIn(this.pose, 'Sit', this.clock / MOVES.Sit.seconds * .55, 1); this.settle(dt); this.coat?.turn(-70); }
  fall() { this.play('Fall', { stay: true, quick: .1 }); }
  /** Lying still after a fall, or falling. */
  lie(dt) { this.clock += dt; if (!this.act) this.fall(); this.tickAct(dt); this.settle(dt); }
}

// ------------------------------------------------------------ the City
class City {
  constructor(act, scene, sound) {
    this.act = act; this.rows = act.map.length; this.sound = sound;
    this.group = new THREE.Group(); scene.add(this.group);
    this.rng = seeded(4711 + this.rows * 13); this.boxes = []; this.pipes = []; this.lamps = [];
    this.tremor = 0; this.shut = 'b'; this.shift = 'off'; this.time = 0; this.dust = 0; this.clock = 0; this.marks = {};
    this.hz = { t: 0, level: 0, n: 0, soon: false }; this.ventT = this.steam = this.grit = 0; this.dim = 1; this.drops = false; this.drop = 0; this.dropT = 30;
    this.build(); this.hazards();
  }
  dispose() {
    this.group.removeFromParent();
    this.group.traverse(o => { if (o.isInstancedMesh) o.dispose(); if (o.isSprite) o.material.dispose(); });
  }
  pick(a, b) { return a + this.rng() * (b - a); }
  box(center, size, grey, round = false) { const list = round ? this.pipes : this.boxes; list.push({ c: center, s: size, g: grey, show: true }); return list.length - 1; }
  pos(r, c) { return V(r * TILE, (c - MID) * TILE, 0); }
  cellAt(p) { return [Math.round(p.x / TILE), Math.round(p.y / TILE) + MID]; }
  get(r, c) { return r >= 0 && r < this.rows && c >= 0 && c < COLS ? this.cells[r * COLS + c] : null; }
  at(p) { return this.get(...this.cellAt(p)); }
  find(m) { return this.marks[m] || []; }
  point(m, other) { const f = this.find(m)[0]; return f ? this.pos(...f) : other; }

  build() {
    const G = [.09, .17, .26, .36].map(g => g * this.act.look.stone);
    this.cells = [];
    this.act.map.forEach((line, r) => [...line].forEach((m, c) => {
      (this.marks[m] ||= []).push([r, c]);
      const hard = m === '@', gate = 'abd'.includes(m), base = this.pos(r, c);
      const cell = { m, r, c, hard, gate, wall: hard || m === '#' || m === this.shut || m === 'd', floor: m !== ' ' && !hard, cover: m === 'c', pocket: 'hHlnC'.includes(m), carved: false, gone: false, seen: false, h: 0 };
      const deep = line.includes('@') ? 1600 : 100;   // rooms sit on solid mass, bridges on nothing
      if (cell.floor) cell.floorBox = this.box(add(base, V(0, 0, -deep / 2)), V(TILE, TILE, deep), (r + c) % 7 ? G[2] : G[1]);
      if (hard || gate || m === '#') {
        const slab = seeded((r / 3 | 0) * 97 + (c / 4 | 0) * 31 + 5); slab();
        cell.h = gate ? GATE : 1100 + slab() * 1500 + (hard ? 900 : 0);
        if (hard && slab() < .14) cell.h += 3000 + slab() * 8000;   // a tower that goes on up into the haze
        cell.wallBox = this.box(base, V(TILE, TILE, TILE), gate ? G[3] : G[slab() * 3 | 0]);
        this.placeWall(cell); if (!gate) this.detail(base, cell.h, G);
      }
      if (cell.cover) this.box(add(base, V(0, 0, COVER / 2)), V(330, 330, COVER), G[3]);
      if (m === 'g' || m === 'i') this.find1(m, base); if (m === 'k') this.switch1(base);
      if (m === 'L' || m === 'l') this.lamp(add(base, V(150, 150, 0)), m === 'l');
      this.cells.push(cell);
    }));
    // Solid mass far below the rooms, except under shafts. Bridges have nothing under them.
    this.markShafts(); const mass = (r, c) => { const d = this.get(r, c); return !!d && !d.shaft && this.act.map[r].includes('@'); };
    const runEnd = (r, c) => { if (!mass(r, c) || mass(r, c - 1)) return -1; while (mass(r, c + 1)) c++; return c; };
    for (let r = 0; r < this.rows; r++) {
      if (!this.act.map[r].includes('@')) continue;
      if (r % 4 === 3) this.box(V(r * TILE, 0, 3000 + 250 * (r % 3) + ((r / 24 | 0) % 3) * 2100), V(320, COLS * TILE * 1.6, 420), G[0]);
      for (let c = 0; c < COLS; c++) {
        const end = runEnd(r, c); if (end < 0 || runEnd(r - 1, c) === end) continue; let last = r; while (runEnd(last + 1, c) === end) last++;
        const p = this.pos(r, c), q = this.pos(last, end); this.box(V((p.x + q.x) / 2, (p.y + q.y) / 2, -21500), V(q.x - p.x + TILE, q.y - p.y + TILE, 40000), G[0]);
      }
    }
    for (const e of this.find('E')) this.box(add(this.pos(...e), V(0, 0, -20600)), V(900, 900, 41000), G[0]);
    this.distance(G); this.flush(); this.lightUp(); this.kitUp(); this.dress(); this.clothe(G);

    const N = 140; this.bits = new THREE.InstancedMesh(SHAPES.cube, new THREE.MeshLambertMaterial({ color: 0x8b9095 }), N);
    this.bits.frustumCulled = false; this.debris = Array.from({ length: N }, () => ({ life: 0, p: V(), v: V(), s: rand(5, 26) })); this.next = 0;
    this.group.add(this.bits); this.drawBits();
  }
  /** Furnishes the act: props against walls, cables across gaps. The same rule runs in Unreal, so both versions match. */
  dress() {
    const roll = (r, c, k) => ((Math.imul(r + 7, 73856093) ^ Math.imul(c + 3, 19349663) ^ Math.imul(k + 1, 83492791)) >>> 0) % 1000, sets = {}, solid = (r, c) => { const d = this.get(r, c); return d && !d.gate && (d.hard || d.m === '#'); };
    const add1 = (kind, p, yaw, stretch, wall) => { const key = kind + City.block(p.x, p.y); (sets[key] ||= []).push({ p, yaw, stretch }); if (wall) (wall.props ||= []).push([key, sets[key].length - 1]); };
    for (const c of this.cells) {
      if (!c.floor || c.wall || c.gate || c.cover || !this.act.map[c.r].includes('@')) continue;
      const cable = solid(c.r, c.c - 1) && !solid(c.r, c.c) && roll(c.r, c.c, 0) < (c.pocket ? 350 : 170);
      if (cable) { let e = c.c; while (e < COLS && !solid(c.r, e)) e++; const n = e - c.c; if (n <= 9) add1('cable', V(c.r * TILE + roll(c.r, c.c, 1) % 200 - 100, (c.c + (n - 1) / 2 - MID) * TILE, 560 + roll(c.r, c.c, 2) % 260), 0, n); }
      if (!'.hs'.includes(c.m) || roll(c.r, c.c, 3) >= (c.pocket ? 520 : 480)) continue;
      const side = [[1, 0, 180], [-1, 0, 0], [0, 1, -90], [0, -1, 90]].find(([x, y]) => solid(c.r + x, c.c + y)); if (!side) continue;
      const set = c.pocket ? ['bedroll', 'crate', 'stove'] : this.act.look.props, kind = set[roll(c.r, c.c, 4) % set.length], o = this.pos(c.r, c.c);
      add1(kind, V(o.x + side[0] * 168, o.y + side[1] * 168), side[2], 1, this.get(c.r + side[0], c.c + side[1]));
    }
    for (const m of this.find('l')) { const o = this.pos(...m); for (const k of ['plant', 'leaves']) add1(k, V(o.x + 95, o.y + 40), 0, 1); }
    this.stoves = Object.keys(sets).filter(k => k.startsWith('stove')).flatMap(k => sets[k].map(s => s.p)); const mats = {}; this.props = {}; const grey = { growth: .16, rubble: .3, sign: .3, bedroll: .2 };
    for (const key in sets) {
      const [k] = key.split('|'), g = (grey[k] || .22) * this.act.look.stone, mat = mats[k] ||= shaded(k === 'leaves' ? FX.leaf() : k === 'bedroll' ? clothMat(g) : k === 'rubble' || k === 'growth' || k === 'cable' ? plainMat(k === 'cable' ? .05 : g) : metalMat(g));
      const m = this.props[key] = new THREE.InstancedMesh(part('prop_' + k), mat, sets[key].length); m.castShadow = m.receiveShadow = true; m.userData.list = sets[key];
      sets[key].forEach((s, i) => this.placeProp(key, i, true)); m.computeBoundingSphere(); this.group.add(m);
    }
  }
  /** Hangs the Blender skin on the plain walls: a piece at walking height, taller ones above it, a lip at every drop. The same rule runs in Unreal.
   *  It is drawn in blocks of 8 rows by 10 columns, so that only the ones near the camera cost anything. */
  clothe(G) {
    const roll = (r, c, k) => ((Math.imul(r + 7, 73856093) ^ Math.imul(c + 3, 19349663) ^ Math.imul(k + 1, 83492791)) >>> 0) % 1000, sets = {};
    const wallAt = (r, c) => { const d = this.get(r, c); return d && d.wallBox !== undefined && !d.gate ? d : null; }, shade = d => this.boxes[d.wallBox].g;
    const put = (kind, x, y, z, yaw, tall, g, wall) => { const key = kind + City.block(x, y), list = sets[key] ||= []; list.push({ x, y, z, yaw, tall, g }); if (wall) (wall.skin ||= []).push([key, list.length - 1]); };
    for (const c of this.cells) {
      const o = this.pos(c.r, c.c), lined = this.act.map[c.r].includes('@');
      if (c.cover) put('cover_skin', o.x, o.y, 0, 0, 1, G[3]);
      if (c.wall && !c.gate) continue;
      for (const [k, [x, y, yaw]] of [[1, 0, 180], [-1, 0, 0], [0, 1, -90], [0, -1, 90]].entries()) {
        const w = wallAt(c.r + x, c.c + y);
        if (!w) {      // a drop: the lip hangs on the floor's edge and faces out over it
          const n = this.get(c.r + x, c.c + y); if (c.floor && n && n.m === ' ') put('edge_lip', o.x + x * 200, o.y + y * 200, 0, yaw + 180, 1, G[2]); continue;
        }
        const at = [o.x + x * 200, o.y + y * 200], g = shade(w), n = roll(c.r * 5 + k, c.c, 6), top = w.h;
        if (c.floor && n < 860) put('face_' + FACES[roll((c.r / 3 | 0) * 3 + k, c.c / 2 | 0, 7) < 400 ? 0 : roll(c.r * 5 + k, c.c, 8) % FACES.length], ...at, 0, yaw, 1, g, w);
        let z = 400; const kind = HIGHS[roll((c.r / 4 | 0) * 5 + k, c.c / 4 | 0, 9) % HIGHS.length];
        for (let i = 0; z + 500 < Math.min(top, 3300); i++, z += 700) if (roll(c.r * 5 + k, c.c, 20 + i) < 780) { const name = roll(c.r * 5 + k, c.c, 30 + i) < 640 ? kind : HIGHS[roll(c.r * 5 + k, c.c, 40 + i) % HIGHS.length], tall = Math.min(1, (top - z) / 700); put('high_' + name, ...at, z, yaw, tall, g, w); if (name === 'slots') put('high_slots_glow', ...at, z, yaw, tall, 1, w); }
        if (top < 3300) put('high_top', ...at, top - 4, yaw, 1, g, w);
      }
      if (lined && c.floor && !c.wall && c.r % 5 === 2 && wallAt(c.r, c.c - 1)) {      // steel across the street
        let e = c.c; while (e < COLS && !wallAt(c.r, e)) e++; if (e - c.c <= 12 && e < COLS && roll(c.r, c.c, 11) < 620) for (let q = c.c; q < e; q++) put('truss_piece', o.x, (q - MID) * TILE, 820 + roll(c.r, c.c, 12) % 420, 0, 1, G[1]);
      }
    }
    this.skins = {}; const q = new THREE.Quaternion(), up = new THREE.Vector3(0, 1, 0);
    for (const key in sets) {
      const [kind] = key.split('|'), list = sets[key], lit = kind.endsWith('_glow'), m = this.skins[key] = new THREE.InstancedMesh(part(kind), lit ? (City.windows ||= new THREE.MeshBasicMaterial({ color: 0xaebccb, side: THREE.DoubleSide })) : this.skinMaterial(), list.length);
      m.userData = { skin: !lit, list }; m.castShadow = /ledge|boxes|mains|truss/.test(kind); m.receiveShadow = !lit;
      list.forEach((s, i) => { this.placeSkin(key, i, true); if (!lit) { const g = s.g * (.92 + .16 * ((i * 37 % 11) / 11)); m.setColorAt(i, new THREE.Color(g * .96, g, g * 1.05)); } }); m.computeBoundingSphere(); this.group.add(m);
    }
  }
  placeSkin(key, i, show) {
    const m = this.skins[key], s = m.userData.list[i], k = show ? 1 : 0; m.setMatrixAt(i, new THREE.Matrix4().compose(toThree(s), new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), -s.yaw * D2R), new THREE.Vector3(k, k * s.tall, k))); m.instanceMatrix.needsUpdate = true;
  }
  /** Which block of the map a place is in, as the end of a name: |row|column. */
  static block(x, y) { return '|' + Math.max(0, x / TILE / 8 | 0) + '|' + ((y / TILE + MID) / 10 | 0); }
  /** Skips the blocks that are too far to matter. The plain textured walls behind them stay. A little way off, and everywhere on Low, wall pieces lose their bevels. */
  cull(at, dense) {
    if (dense) this.cullKit(at, dense);
    const reach = [3000, 4800, 8000][FX.level], fine = City.plain ? -1 : [1400, 2400, 4000][FX.level]; for (const all of [this.skins, this.props]) for (const key in all) {
      const [, r, c] = key.split('|'), dx = Math.max(0, Math.abs((+r + .5) * 8 * TILE - at.x) - 4 * TILE), dy = Math.max(0, Math.abs((+c * 10 + 5 - MID) * TILE - at.y) - 5 * TILE); const away = Math.hypot(dx, dy); if (all === this.skins && MODELS.parts[key.split('|')[0] + '_far']) all[key].geometry = part(key.split('|')[0] + (away > fine ? '_far' : '')); all[key].visible = away < (key.startsWith('high_slots_glow') || key.startsWith('truss') ? 2 : 1) * reach;
    }
  }
  placeProp(kind, i, show) {
    const m = this.props[kind], s = m.userData.list[i], q = new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), -s.yaw * D2R), k = show ? 1 : 0;
    m.setMatrixAt(i, new THREE.Matrix4().compose(toThree(s.p), q, new THREE.Vector3(kind.startsWith('cable') ? s.stretch * k : k, k, k))); m.instanceMatrix.needsUpdate = true;
  }
  detail(base, top, G) {
    if (this.rng() < .35) this.box(add(base, V(0, 0, this.pick(600, top))), V(450, 450, this.pick(30, 110)), G[this.rng() * 4 | 0]);
    if (this.rng() < .3) this.box(add(base, V(this.pick(-150, 150), (this.rng() < .5 ? -1 : 1) * 215, 250 + top / 2)), V(38, 38, top - 500), G[1], true);
  }
  /** Finds holes large enough to have no bottom. Small pits keep the solid mass 15 m below. */
  markShafts() {
    const seen = new Set();
    for (const c of this.cells) {
      if (c.m !== ' ' || seen.has(c)) continue; const hole = [c]; seen.add(c);
      for (let h = 0; h < hole.length; h++) for (const [x, y] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const n = this.get(hole[h].r + x, hole[h].c + y); if (n && n.m === ' ' && !seen.has(n)) { seen.add(n); hole.push(n); } }
      if (hole.length >= 30) for (const h of hole) h.shaft = true;
    }
  }
  /** A large Blender piece stretched to fill a box. */
  mega(name, c, s, grey) { name += `|${c.y > 0}|${name === 'span' || name === 'rib' ? 0 : Math.floor(c.x / 9000)}`; ((this.kit ||= {})['mega_' + name] ||= []).push({ c, s, g: grey }); if (/^(tower|stack)/.test(name)) (this.kit['mega_' + name.replace('|', '_glow|')] ||= []).push({ c, s, g: 1 }); }
  kitUp() {
    this.kitMesh = Object.entries(this.kit || {}).map(([key, list]) => { const [name] = key.split('|');
      const lit = name.endsWith('_glow'), m = new THREE.InstancedMesh(part(lit ? name + '_far' : name), lit ? (City.windows ||= new THREE.MeshBasicMaterial({ color: 0xaebccb, side: THREE.DoubleSide })) : this.wallMaterial(), list.length), long = name === 'mega_span' || name === 'mega_rib', d = V(1000, long ? 10000 : 1000, name === 'mega_span' ? 1000 : 10000), k = new THREE.Matrix4(); m.userData.stone = !lit;
      list.forEach((b, i) => { k.makeScale(b.s.y / d.y, b.s.z / d.z, b.s.x / d.x); k.setPosition(toThree(b.c)); m.setMatrixAt(i, k); m.setColorAt(i, new THREE.Color(b.g * .96, b.g, b.g * 1.05)); });
      m.computeBoundingSphere(); this.group.add(m); m.userData.list = list; m.userData.all = [m.instanceMatrix.array.slice(), m.instanceColor.array.slice()];
      if (!lit && MODELS.parts[name + '_far']) { const f = m.userData.far = new THREE.InstancedMesh(part(name + '_far'), m.material, list.length); f.setColorAt(0, new THREE.Color()); f.userData.stone = true; f.boundingSphere = m.boundingSphere; this.group.add(f); }
      return m;
    });
  }
  /** Leaves out the towers that the fog hides completely. dense is the fog's density. */
  cullKit(at, dense) {
    const far = 2.4 / dense, fine = City.plain ? 3000 : [9000, 16000, 30000][FX.level], o = this.kitAt; if (o && o.far === far && o.fine === fine && Math.hypot(at.x - o.x, at.y - o.y, at.z - o.z) < 500) return; this.kitAt = { x: at.x, y: at.y, z: at.z, far, fine };
    const gap = (a, c, s) => Math.max(0, Math.abs(a - c) - s / 2);
    for (const m of this.kitMesh) {
      const [M, C] = m.userData.all, meshes = [m, m.userData.far], n = [0, 0];
      m.userData.list.forEach((b, i) => {
        const away = Math.hypot(gap(at.x, b.c.x, b.s.x), gap(at.y, b.c.y, b.s.y), gap(at.z, b.c.z, b.s.z)); if (away > far + 500) return;
        const k = meshes[1] && away > fine ? 1 : 0, to = meshes[k]; to.instanceMatrix.array.set(M.subarray(i * 16, i * 16 + 16), n[k] * 16); to.instanceColor.array.set(C.subarray(i * 3, i * 3 + 3), n[k] * 3); n[k]++;
      });
      meshes.forEach((to, k) => { if (to) { to.count = n[k]; to.visible = n[k] > 0; to.instanceMatrix.needsUpdate = to.instanceColor.needsUpdate = true; } });
    }
  }
  distance(G) {
    this.farFrom = this.boxes.length;      // everything after this is scenery that casts no shadow
    const L = this.rows * TILE, some = (a, b) => this.pick(a, b), side = () => this.rng() < .5 ? -1 : 1;
    for (let i = 0; i < 260 + this.rows * 3; i++) {
      const y = side(), away = HALF + 1000 + 60000 * this.rng() ** 2, s = V(some(600, 6400), some(600, 5200), some(16000, 90000));
      const c = V(some(-9000, L + 30000), y * (away + s.y / 2), some(-16000, 16000)), g = G[this.rng() * 2 | 0];
      if (i % 11 === 0) this.mega('shaft', c, V(s.x, s.x, s.z), g); else if (away < HALF + 16000) this.mega(i % 2 ? 'tower' : 'stack', c, s, g); else this.box(c, s, g);
      if (i % 3 === 0) this.box(V(c.x, c.y, some(-6000, 9000)), V(s.x * 1.5, s.y * 1.8, some(80, 420)), G[1]);
    }
    // Spans as long as a city, crossing far overhead and far below, with shafts hanging from them.
    for (let x = 6000; x < L; x += some(7000, 15000)) {
      const up = this.rng() < .7, z = up ? some(14000, 30000) : -some(5000, 16000), deep = some(900, 3200); this.mega('span', V(x, 0, z), V(some(1200, 4200), 170000, deep), G[0]);
      for (let i = 0; up && i < 3; i++) { const hang = some(3000, 9000); this.mega('shaft', V(x, side() * some(HALF, 40000), z - deep / 2 - hang / 2), V(1400, 1400, hang), G[1]); }
    }
    for (let r = 14; r < this.rows; r += 26) this.mega('rib', V(r * TILE, 0, 2600 + 900 * (r % 3)), V(1500, HALF * 2 + 5600, 17000), G[r % 2]);   // arches over the whole City
    this.lines = []; for (let r = 27; r < this.rows; r += 26) {      // rails for the trams, between the arches and above most walls. The tallest have them run through
      const x = r * TILE; this.box(V(x, 0, 6200), V(260, 90000, 160), G[0]); this.box(V(x, 0, 6350), V(90, 90000, 140), G[0]); for (const s of [-1, 1]) this.box(V(x + 260, s * (HALF + 900), -3500), V(260, 420, 20000), G[0]); this.lines.push(x);
    }
    for (let i = 0; i < 40; i++) this.box(V(i % 2 ? -some(3500, 16000) : L + some(9000, 40000), some(-24000, 24000), some(-9000, 9000)), V(some(800, 2500), some(2200, 9200), some(20000, 80000)), G[0]);
    this.builders = Array.from({ length: 10 }, (_, i) => this.box(V(0, (i % 2 ? 1 : -1) * (HALF + 1600 + 900 * i), 900 + 1300 * i), V(1500 + 420 * i, 700 + 160 * i, 520 + 130 * i), G[3]));
  }
  /** A charge cell (g) or a record (i). */
  find1(m, p) {
    const cell = m === 'g', node = new THREE.Group(), body = new THREE.Mesh(part(cell ? 'find_core' : 'find_record'), cell ? glowMat : (City.post ||= plainMat(.3))); node.add(body); if (cell) node.add(new THREE.Mesh(part('find_cell'), City.metal ||= metalMat(.3)));
    const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: City.glow(), blending: THREE.AdditiveBlending, depthWrite: false, fog: false, opacity: cell ? .8 : .3 })); s.scale.setScalar(cell ? 260 : 420); s.position.set(0, cell ? 88 : 150, 0); node.add(s);
    node.position.copy(toThree(p)); this.group.add(node); (this.finds ||= []).push({ m, p, i: (this.finds || []).filter(f => f.m === m).length, body, s, taken: false });
  }
  // ---- switches. A door opens when every switch above it on the map has been thrown.
  switch1(p) {
    const node = new THREE.Group(), body = new THREE.Mesh(part('switch_lever'), City.post ||= plainMat(.3)); node.add(new THREE.Mesh(part('switch_base'), City.metal ||= metalMat(.3)), body); body.position.y = 112; body.rotation.z = -40 * D2R;
    const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: City.glow(), blending: THREE.AdditiveBlending, depthWrite: false, fog: false, opacity: .7 })); s.scale.setScalar(420); s.position.set(0, 185, 40); node.add(s);
    node.position.copy(toThree(p)); this.group.add(node); (this.finds ||= []).push({ m: 'k', p, i: 0, body, s, taken: false });
  }
  switches(thrown) { return (this.finds || []).filter(f => f.m === 'k' && f.taken === thrown).length; }
  switchNear(p) { return this.finds?.find(f => f.m === 'k' && !f.taken && dist2(f.p, p) < 260 && Math.abs(p.z) < 300); }
  throwOne(f) { f.taken = true; f.body.rotation.z = 40 * D2R; f.s.material.opacity = .18; }
  /** Opens every door that has no waiting switch above it. Returns true if one moved. */
  switchDoors() {
    if (!this.find('k').length) return false; let moved = false;
    for (const c of this.find('d')) { const d = this.get(...c); if (d.wall && !this.finds.some(f => f.m === 'k' && !f.taken && f.p.x < d.r * TILE)) { d.wall = false; this.placeWall(d); moved = true; } }
    return moved;
  }

  // ---- hazards
  floodable(c) { return !!c && c.floor && !c.pocket && c.m !== '#' && this.act.map[c.r].includes('@'); }
  hazards() {
    const put1 = (mesh, list) => { mesh.frustumCulled = false; list.forEach((k, i) => mesh.setMatrixAt(i, k)); this.group.add(mesh); return mesh; };
    if (this.act.hazard === 'Tide') {
      // One thin sheet of water for each run of floor. Bridges and pockets stay dry.
      const runs = []; for (let r = 0; r < this.rows; r++) for (let c = 0; c < COLS; c++) { const a = c; while (this.floodable(this.get(r, c))) c++; if (c > a) runs.push(new THREE.Matrix4().makeScale(TILE * (c - a), 10, TILE).setPosition(((a + c - 1) / 2 - MID) * TILE, 0, -r * TILE)); }
      this.water = put1(new THREE.InstancedMesh(SHAPES.cube, new THREE.MeshPhongMaterial({ color: 0x1d2123, specular: 0xc4d4e0, shininess: 60, transparent: true, opacity: .84, emissive: 0x070a0c }), runs.length), runs); this.water.position.y = -30;
    }
    const vents = this.find('v'); if (!vents.length) return;
    put1(new THREE.InstancedMesh(part('vent_grate'), metalMat(.24), vents.length), vents.map(c => new THREE.Matrix4().setPosition(toThree(this.pos(...c)))));
    this.jets = new THREE.InstancedMesh(new THREE.PlaneGeometry(1, 1), City.flame ||= flameMat(), VENT.jets); this.jets.frustumCulled = false; this.jets.count = 0; this.group.add(this.jets); this.fires = [];
  }
  /** 0 while the vent on this tile is firing. A large number if there is no vent. */
  toFire(r, c) { const d = this.get(r, c); return d?.m === 'v' && !d.gone ? Math.max(0, VENT.fires - (this.ventT + (r * 7 + c * 3) % 5 * 1.4) % VENT.period) : 1000; }
  /** True once the last switch has been thrown and the builders have stopped. */
  still() { return !!this.find('k').length && !this.switches(false); }
  /** True close to a firing vent or anything else so loud that nobody can hear a footstep. */
  roaring(p) { if (this.thud?.t > 0 && Math.abs(p.x - this.thud.x) < this.thud.r) return true; if (this.loud && dist2(p, this.loud.p) < this.loud.r) return true; if (!this.jets) return false; const [r, c] = this.cellAt(p); for (let x = -2; x <= 2; x++) for (let y = -2; y <= 2; y++) if (this.toFire(r + x, c + y) <= 0) return true; return false; }
  gust(p, low) {
    if (this.act.hazard !== 'Wind' || !this.hz.level || this.isPocket(p)) return 0; const side = this.hz.n % 2 ? -1 : 1;
    for (let d = 200; d <= 1000; d += 200) { const c = this.at(V(p.x, p.y - side * d)); if (c && c.wall && !c.carved) return 0; }   // out of the wind
    return side * GUST * this.hz.level * (low ? .2 : 1);
  }
  flood(p) { return this.act.hazard === 'Tide' && (p.z || 0) < 260 && this.floodable(this.at(p)) ? this.hz.level : 0; }
  sight(low) { return this.act.hazard === 'Dark' ? mix(1, .42, this.hz.level) : this.act.hazard === 'Tide' && low ? mix(1, .5, this.hz.level) : mix(1, .6, this.drop); }
  /** A bolt or a blast that passes through the head of a lamp puts it out. The lamps where people live are out of reach. Returns the lamp. */
  breakLamp(a, b) {
    const d = V(b.x - a.x, b.y - a.y, b.z - a.z), L = d.x ** 2 + d.y ** 2 + d.z ** 2 || 1; let hit = null;
    for (const l of this.lamps) {
      if (l.home || l.off || !l.head) continue; const t = clamp(((l.head.x - a.x) * d.x + (l.head.y - a.y) * d.y + (l.head.z - a.z) * d.z) / L, 0, 1);
      if (dist3(l.head, add(a, d, t)) < 85) { hit = l; l.off = true; this.shine(); this.burst(l.head, 6, 260); }
    }
    return hit;
  }
  /** True under a broken lamp, where no other lamp reaches. */
  isDark(p) { let dark = false; for (const l of this.lamps) if (l.head && dist2(l.head, p) < 1100) { if (!l.off) return false; dark = true; } return dark; }
  hearing() { return this.act.hazard === 'Dark' ? mix(1, 1.5, this.hz.level) : 1; }
  scaleLamps(want) {
    if (Math.abs(want - this.dim) <= .02) return; this.dim = want; this.shine();
  }
  /** In acts without another hazard the power drops now and then: the lamps fade and nothing sees as far. */
  tickPower(dt) {
    const was = this.dropT, begins = DROP.calm + DROP.warn; this.dropT += dt; if (was < DROP.calm && this.dropT >= DROP.calm) this.sound.play('down', .5);
    if (this.dropT >= begins + DROP.on) this.dropT = rand(0, 35);
    this.drop = clamp(Math.min(this.dropT - begins, begins + DROP.on - this.dropT) / 1.2, 0, 1); this.scaleLamps(this.dropT >= DROP.calm && this.dropT < begins ? (Math.random() < .3 ? .3 : 1) : mix(1, .25, this.drop));
  }
  tickHazard(dt, near) {
    const kind = HAZARDS[this.act.hazard], h = this.hz;
    if (kind) {
      const [calm, warn, on, ramp, cry] = kind, begins = calm + warn, all = begins + on, was = h.soon; if ((h.t += dt) >= all) { h.t -= all; h.n++; }
      h.soon = h.t >= calm && h.t < begins; h.level = h.t < begins ? 0 : clamp(Math.min(h.t - begins, all - h.t) / ramp, 0, 1); if (h.soon && !was) this.sound.play(cry, .8);
      if (this.water) this.water.position.y = mix(-30, 50, h.level);
      if (this.act.hazard === 'Wind' && (h.soon || h.level) && (this.grit -= dt) <= 0) {   // grit shows which way it blows
        const side = h.n % 2 ? -1 : 1; this.grit = h.soon ? .14 : .03; this.burst(add(near, V(rand(-900, 900), -900 * side, rand(0, 420))), 1, 60); this.debris[this.next].v = V(0, side * (h.soon ? 900 : 2300), 160);
      }
      if (this.act.hazard === 'Dark') this.scaleLamps(h.soon ? (Math.random() < .25 ? .25 : 1) : 1 - h.level);
    } else if (this.drops) this.tickPower(dt);
    if (!this.jets) return; this.ventT += dt; this.steam -= dt; this.fires.length = 0;
    const [r0, c0] = this.cellAt(near), k = City.tmp ||= new THREE.Matrix4(); let n = 0;
    for (let ring = 0; ring < 16 && n < VENT.jets; ring++) for (let x = -ring; x <= ring; x++) for (let y = -ring; y <= ring; y += Math.abs(x) === ring ? 1 : Math.max(1, 2 * ring)) {
      const wait = this.toFire(r0 + x, c0 + y); if (wait > VENT.warn || n >= VENT.jets) continue; const fire = wait <= 0, since = (this.ventT + ((r0 + x) * 7 + (c0 + y) * 3) % 5 * 1.4) % VENT.period - VENT.fires, tall = fire ? 700 * Math.min(1, .35 + since * 3) : 70 + 90 * (VENT.warn - wait), wide = fire ? 300 : 70, p = this.pos(r0 + x, c0 + y);
      k.makeScale(wide, tall, 1).setPosition(p.y, tall / 2, -p.x); this.jets.setMatrixAt(n++, k);
      if (fire) { this.fires.push(add(p, V(0, 0, 220))); if (ring < 5 && this.steam <= 0) { this.steam = 1; this.sound.at('steam', p, .7, 2600); } }
    }
    this.jets.count = n; this.jets.instanceMatrix.needsUpdate = true; City.flame.uniforms.time.value = this.ventT;
  }
  /** Picks up a charge cell or reads a record within reach. Returns its number, or -1. */
  take(p, m) {
    const f = this.finds?.find(f => f.m === m && !f.taken && dist2(f.p, p) < 200 && Math.abs(p.z) < 300); if (!f) return -1;
    f.taken = true; f.s.visible = false; if (m === 'g') f.body.visible = false; return f.i;
  }
  /** A soft, lumpy ball, for clouds. */
  static soot() { return City.sootMap ||= (() => { const c = document.createElement('canvas'); c.width = c.height = 128; const x = c.getContext('2d'); for (let i = 0; i < 40; i++) { const a = i * 2.4, d = 30 * Math.sqrt(i / 40), r = 30 - 12 * i / 40, u = 64 + Math.cos(a) * d, v = 64 + Math.sin(a) * d, g = x.createRadialGradient(u, v, 0, u, v, r), l = 150 + (i * 37 % 100); g.addColorStop(0, `rgba(${l},${l},${l},.3)`); g.addColorStop(1, `rgba(${l},${l},${l},0)`); x.fillStyle = g; x.fillRect(0, 0, 128, 128); } return new THREE.CanvasTexture(c); })(); }
  static glow() { return City.halo ||= (() => { const c = document.createElement('canvas'); c.width = c.height = 128; const x = c.getContext('2d'), g = x.createRadialGradient(64, 64, 2, 64, 64, 64); g.addColorStop(0, 'rgba(255,255,255,.95)'); g.addColorStop(.12, 'rgba(225,238,248,.38)'); g.addColorStop(.45, 'rgba(200,220,235,.1)'); g.addColorStop(1, 'rgba(200,220,235,0)'); x.fillStyle = g; x.fillRect(0, 0, 128, 128); return new THREE.CanvasTexture(c); })(); }
  lamp(p, home) {
    this.box(add(p, V(0, 0, 260)), V(14, 14, 520), .17, true); const o = Object.assign(add(p, V(-150, -150, 470)), { home, head: add(p, V(0, 0, 535)) }); this.lamps.push(o);
  }
  /** All lamp heads are one draw call, and all their halos another. A halo always faces the camera, as a sprite does. */
  lightUp() {
    const list = this.shining = this.lamps.filter(l => l.head), k = new THREE.Matrix4(); if (!list.length) return;
    const mat = City.haloMat ||= (() => { const m = new THREE.MeshBasicMaterial({ map: City.glow(), blending: THREE.AdditiveBlending, transparent: true, depthWrite: false, fog: false, opacity: .55 }); m.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <project_vertex>', 'vec4 mvPosition = modelViewMatrix * instanceMatrix * vec4(0., 0., 0., 1.); mvPosition.xy += position.xy; gl_Position = projectionMatrix * mvPosition;'); }; return m; })();
    this.bulbs = new THREE.InstancedMesh(SHAPES.cube, glowMat, list.length); this.halos = new THREE.InstancedMesh(City.card ||= new THREE.PlaneGeometry(900, 900), mat, list.length);
    list.forEach((l, i) => this.halos.setMatrixAt(i, k.makeTranslation(...toThree(add(l.head, V(0, 0, -7))).toArray()))); for (const m of [this.bulbs, this.halos]) { m.frustumCulled = false; this.group.add(m); } this.shine();
  }
  /** Shows how bright each lamp is now. */
  shine() {
    const k = new THREE.Matrix4(), c = new THREE.Color(); if (!this.halos) return;
    this.shining.forEach((l, i) => { const on = l.off ? 0 : l.home ? 1 : this.dim, s = l.off || on <= .4 ? 0 : 1, at = toThree(l.head); k.makeScale(34 * s, 10 * s, 34 * s).setPosition(at.x, at.y - 7, at.z); this.bulbs.setMatrixAt(i, k); this.halos.setColorAt(i, c.setScalar(on)); });
    this.bulbs.instanceMatrix.needsUpdate = true; this.halos.instanceColor.needsUpdate = true;
  }
  /** For the Blender pieces that hang on the walls. */
  skinMaterial() { const w = this.act.look.walls === 'panel' ? 'concrete' : this.act.look.walls; return (City.mats ||= {})['skin' + w + (FX.level ? 1 : 0)] ||= worldMaterial(w, true); }      // no windows on pipes
  wallMaterial() { return (City.mats ||= {})[this.act.look.walls + (FX.level ? 1 : 0)] ||= worldMaterial(this.act.look.walls); }
  /** Swaps materials when the detail setting changes. */
  restyle() { for (const m of [this.boxMesh, this.farMesh, this.pipeMesh, ...this.kitMesh, ...this.kitMesh.map(m => m.userData.far)]) if (!m) continue; else if (m.userData.stone !== false) m.material = this.wallMaterial(); for (const m of Object.values(this.skins || {})) if (m.userData.skin) m.material = this.skinMaterial(); }
  flush() {
    const make = (list, geo) => {
      const m = new THREE.InstancedMesh(geo, this.wallMaterial(), list.length); m.frustumCulled = false;
      list.forEach((b, i) => m.setColorAt(i, new THREE.Color(b.g * .96, b.g, b.g * 1.05))); m.receiveShadow = true; this.group.add(m); return m;
    };
    this.boxMesh = make(this.boxes.slice(0, this.farFrom), SHAPES.cube); this.farMesh = make(this.boxes.slice(this.farFrom), SHAPES.cube); this.boxMesh.castShadow = true; this.farMesh.receiveShadow = false; this.pipeMesh = make(this.pipes, SHAPES.cyl);
    this.boxes.forEach((b, i) => this.draw(i)); this.pipes.forEach((b, i) => this.draw(i, true));
  }
  draw(i, round) {
    const far = !round && i >= this.farFrom, mesh = round ? this.pipeMesh : far ? this.farMesh : this.boxMesh; if (!mesh) return;
    const b = (round ? this.pipes : this.boxes)[i], m = City.tmp ||= new THREE.Matrix4(), k = b.show ? 1 : 0;
    m.makeScale(b.s.y * k, b.s.z * k, b.s.x * k); m.setPosition(b.c.y, b.c.z, -b.c.x); mesh.setMatrixAt(far ? i - this.farFrom : i, m); mesh.instanceMatrix.needsUpdate = true;
  }
  placeWall(c, shutAmount = c.wall ? 1 : 0) {
    const b = this.boxes[c.wallBox], base = this.pos(c.r, c.c), low = c.carved ? DOOR : c.gate ? 0 : c.hard ? -1600 : -100, h = c.h - low;
    const drop = c.gate ? (GATE + 110) * (1 - shutAmount) : 0;
    b.c = add(base, V(0, 0, low + h / 2 - drop)); b.s = V(TILE, TILE, h); b.show = !(c.carved && c.gate); this.draw(c.wallBox);
    c.props?.forEach(([k, i]) => this.placeProp(k, i, !c.carved)); c.skin?.forEach(([k, i]) => this.placeSkin(k, i, !c.carved));
  }

  // ---- questions about the grid
  walkable(r, c, unit = true) { const d = this.get(r, c); return !!d && d.floor && !d.gone && !d.cover && (!d.wall || d.carved) && !(unit && d.pocket); }
  isPocket(p) { return !!this.at(p)?.pocket; }
  /** True if something solid blocks the straight line between two points. */
  blocked(a, b) {
    const L = dist3(a, b), n = Math.ceil(L / 25);
    for (let i = 1; i < n; i++) if (this.solid(add(a, V(b.x - a.x, b.y - a.y, b.z - a.z), i / n))) return true;
    return false;
  }
  solid(p) {
    const c = this.at(p); if (!c) return false;
    if (c.wall && p.z < c.h && (!c.carved || (!c.gate && p.z > DOOR))) return true;
    if (c.cover && p.z > 0 && p.z < COVER) { const o = this.pos(c.r, c.c); return Math.abs(p.x - o.x) < 165 && Math.abs(p.y - o.y) < 165; }
    return c.floor && !c.gone && p.z < 0 && p.z > -100;
  }
  near(r, c) {
    for (let k = 0; k < 6; k++) for (let x = -k; x <= k; x++) for (let y = -k; y <= k; y++)
      if (Math.max(Math.abs(x), Math.abs(y)) === k && this.walkable(r + x, c + y)) return [r + x, c + y];
    return [r, c];
  }
  clear(a, b) {
    const L = dist2(a, b); if (!L) return true;
    const ux = (b.x - a.x) / L, uy = (b.y - a.y) / L;
    for (let d = 0; d <= L; d += 80) for (const s of [-110, 110])
      if (!this.walkable(...this.cellAt(V(a.x + ux * d - uy * s, a.y + uy * d + ux * s)))) return false;
    return true;
  }
  path(from, to) {
    const s = this.cellAt(from), g = this.near(...this.cellAt(to)); if (!this.get(...s) || !this.walkable(...g)) return null;
    const id = (r, c) => r * COLS + c, par = new Int32Array(this.cells.length).fill(-1), q = [s], goal = id(...g); par[id(...s)] = id(...s);
    for (let h = 0; h < q.length && par[goal] < 0; h++) for (const [x, y] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const r = q[h][0] + x, c = q[h][1] + y; if (this.walkable(r, c) && par[id(r, c)] < 0) { par[id(r, c)] = id(...q[h]); q.push([r, c]); }
    }
    if (par[goal] < 0) return null;
    const route = []; for (let i = goal; par[i] !== i; i = par[i]) route.unshift(this.pos(i / COLS | 0, i % COLS));
    const out = []; let here = V(from.x, from.y);
    for (let i = 0; i < route.length;) { let far = i; while (far + 1 < route.length && this.clear(here, route[far + 1])) far++; out.push(here = route[far]); i = far + 1; }
    return out;
  }
  /** Pushes a round body out of walls and cover. */
  collide(p, radius) {
    if (p.z < -60) return;
    const [r0, c0] = this.cellAt(p);
    for (let r = r0 - 1; r <= r0 + 1; r++) for (let c = c0 - 1; c <= c0 + 1; c++) {
      const d = this.get(r, c); if (!d) continue;
      const half = d.wall && !d.carved ? 200 : d.cover && p.z < COVER - 5 ? 165 : 0; if (!half) continue;
      const o = this.pos(r, c), nx = clamp(p.x, o.x - half, o.x + half), ny = clamp(p.y, o.y - half, o.y + half), dx = p.x - nx, dy = p.y - ny, L = Math.hypot(dx, dy);
      if (L > 0 && L < radius) { p.x = nx + dx / L * radius; p.y = ny + dy / L * radius; }
      else if (!L) { const ex = p.x - o.x, ey = p.y - o.y; if (Math.abs(ex) > Math.abs(ey)) p.x = o.x + Math.sign(ex || 1) * (half + radius); else p.y = o.y + Math.sign(ey || 1) * (half + radius); }
    }
  }
  ground(p) { for (const [x, y] of [[0, 0], [18, 0], [-18, 0], [0, 18], [0, -18]]) { const d = this.at(V(p.x + x, p.y + y)); if (d && d.floor && !d.gone) return true; } return false; }

  // ---- damage
  /** A sealed wall that only the GBE opens: three wall tiles between solid ones, @###@ on the map. */
  isSeal(r, c) { const m = k => this.get(r, k)?.m; let a = c, b = c; while (m(a) === '#') a--; while (m(b) === '#') b++; return b - a === 4 && m(a) === '@' && m(b) === '@'; }
  carve(start, dir, length) {
    this.cutSeal = false;
    let walls = 0, floors = 0;
    for (let d = 0; d < length; d += 40) {
      const p = add(start, dir, d); if (p.z < -1400) return p;
      const c = this.at(p); if (!c) continue;
      if (c.wall && !c.carved && p.z > 0 && p.z < c.h) {
        if (c.hard || p.z > 750 || walls >= 8) { this.burst(p, 14, 260); return p; }
        walls++; c.carved = true; this.cutSeal ||= this.isSeal(c.r, c.c); this.placeWall(c); this.burst(add(this.pos(c.r, c.c), V(0, 0, 200)), 16, 520);
      }
      if (c.floor && !c.gone && p.z <= 0 && p.z > -100) {
        if (floors >= 2 || c.wall) return p;
        floors++; c.gone = true; this.boxes[c.floorBox].show = false; this.draw(c.floorBox); this.burst(this.pos(c.r, c.c), 16, 420);
      }
    }
    return add(start, dir, length);
  }
  restore() {
    for (const l of this.lamps) l.off = false; this.shine();
    this.shift = 'off'; this.time = 0; this.shut = 'b'; Object.assign(this.hz, { t: 0, n: 0 });   // a new try starts in the calm
    for (const f of this.finds || []) if (f.m === 'g') f.taken = !(f.body.visible = f.s.visible = true);
    for (const c of this.cells) {
      if (c.gate) c.wall = c.m === 'b' || c.m === 'd';
      if (c.gone) { c.gone = false; this.boxes[c.floorBox].show = true; this.draw(c.floorBox); }
      if (c.carved || c.gate) { c.carved = false; this.placeWall(c); }
    }
    this.switchDoors();
  }
  burst(p, n, speed) {
    while (n--) {
      const d = this.debris[this.next = (this.next + 1) % this.debris.length], r = () => rand(-1, 1);
      d.life = rand(1.5, 3); d.v = V(r() * speed, r() * speed, r() * speed); d.p = add(p, V(r() * 110, r() * 110, r() * 110));
    }
  }
  drawBits() {
    const m = new THREE.Matrix4(); this.debris.forEach((d, i) => { const s = d.life > 0 ? d.s : 0; m.makeScale(s, s * .6, s); m.setPosition(d.p.y, d.p.z, -d.p.x); this.bits.setMatrixAt(i, m); });
    this.bits.instanceMatrix.needsUpdate = true;
  }

  // ---- doors and shifting
  lockedNear(p, range) { return this.find('d').some(c => { const d = this.get(...c); return d.wall && !d.carved && dist2(this.pos(...c), p) < range; }); }
  openDoors(p, range) {
    for (const c of this.find('d')) { const d = this.get(...c), o = this.pos(...c); if (d.wall && dist2(o, p) < range) { d.wall = false; this.placeWall(d); this.burst(add(o, V(0, 0, 200)), 10, 120); this.sound.at('impact', o, .7, 3000); } }
  }
  begin() { if (this.shift === 'off' && this.find('a').length) { this.shift = 'warning'; this.time = 0; this.sound.play('rumble', .9); } }
  tick(dt, bodies) {
    this.clock += dt; this.time += dt; if (this.thud) this.thud.t -= dt; const open = this.shut, close = open === 'a' ? 'b' : 'a'; let want = 0;
    if (this.shift === 'resting' && this.time > 40) { this.shift = 'warning'; this.time = 0; this.sound.play('rumble', .9); }
    else if (this.shift === 'warning') {
      want = .45;
      if ((this.dust -= dt) <= 0) { this.dust = .12; for (const m of 'ab') for (const c of this.find(m)) this.burst(add(this.pos(...c), V(rand(-180, 180), rand(-180, 180), 800)), 1, 20); }
      // The wall waits for anyone standing in the gap.
      if (this.time > 5 && !this.find(close).some(c => bodies.some(b => dist2(b, this.pos(...c)) < 340))) {
        this.shift = 'moving'; this.time = 0; for (const c of this.find(close)) { const d = this.get(...c); d.wall = true; d.carved = false; this.placeWall(d, 0); }
      }
    } else if (this.shift === 'moving') {
      want = 1; const t = clamp(this.time / 3, 0, 1);
      for (const c of this.find(close)) this.placeWall(this.get(...c), t);
      for (const c of this.find(open)) this.placeWall(this.get(...c), 1 - t);
      if (t >= 1) { for (const c of this.find(open)) { const d = this.get(...c); d.wall = d.carved = false; this.placeWall(d); } this.shut = close; this.shift = 'resting'; this.time = 0; this.sound.play('impact', 1); }
    }
    this.tremor = ease(this.tremor, want, dt, 3); this.tickHazard(dt, bodies[0]);
    let live = false; for (const d of this.debris) if (d.life > 0) { live = true; d.life -= dt; d.v.z -= 700 * dt; d.p = add(d.p, d.v, dt); }
    if (live || this.live) this.drawBits(); this.live = live;
    const still = this.still();   // after the last switch the builders stop, all but one
    const L = this.rows * TILE; this.builders.forEach((b, i) => { if (still && i) return; this.boxes[b].c.x = Math.abs((this.clock * (90 + 25 * i) + i * 5200) % (L * 2) - L); this.draw(b); });
  }
}

// ------------------------------------------------------------ sound, all synthesised
class Sound {
  constructor() { this.volume = .8; this.voiceOn = this.musicOn = true; this.want = ''; this.ear = { p: V(), yaw: 0 }; this.cache = {}; }
  /** Must be called from a click, tap or key press. */
  wake() {
    try {
      if (!this.ctx) {
        this.ctx = new (window.AudioContext || window.webkitAudioContext)(); this.out = this.ctx.createGain(); this.out.gain.value = this.volume; this.out.connect(this.ctx.destination);
        const d = this.ctx.createBufferSource(); d.buffer = this.drone(); d.loop = true; const g = this.ctx.createGain(); g.gain.value = .4; d.connect(g).connect(this.out); d.start();
      }
      if (this.ctx.state === 'suspended') this.ctx.resume();
      this.load();
    } catch { this.ctx = null; }
  }
  setVolume(v) { this.volume = v; if (this.ctx) this.out.gain.value = v; }
  hush(quiet) { if (this.ctx) quiet ? this.ctx.suspend() : this.ctx.resume(); }
  buffer(s, peak) { let m = 1e-4; for (const x of s) m = Math.max(m, Math.abs(x)); const b = this.ctx.createBuffer(1, s.length, 22050), o = b.getChannelData(0); for (let i = 0; i < s.length; i++) o[i] = s[i] / m * peak; return b; }
  drone() { const s = new Float32Array(8 * 22050), T = 2 * Math.PI; for (let i = 0; i < s.length; i++) { const t = i / 22050, w = .75 + .25 * Math.sin(T * t / 8); s[i] = Math.sin(T * 41 * t) * w + .6 * Math.sin(T * 41.5 * t) + .5 * Math.sin(T * 61.625 * t) + .3 * Math.sin(T * 123.25 * t) * (1.2 - w); } return this.buffer(s, .6); }
  make(name) {
    const R = 22050, T = 2 * Math.PI, { sin, exp, abs, PI } = Math, S = { step: .5, click: .7, shriek: 1.8, down: 1.6, scrape: 1.5, charge: 1.4, blast: 8, rumble: 8, impact: 5, scan: 1.6, rest: 14, gust: 8, steam: 2.2, tide: 7, switch: 2.4, bolt: 1.6, bell: 6 };
    const s = new Float32Array(S[name] * R); let ph = 0;
    for (let i = 0; i < s.length; i++) {
      const t = i / R, n = rand(-1, 1);
      switch (name) {
        case 'step': s[i] = n * exp(-t * 45) + sin(T * 70 * t) * exp(-t * 30); break;
        case 'click': s[i] = sin(T * 1870 * t) * exp(-t * 60) + (t > .11 ? sin(T * 2630 * (t - .11)) * exp(-(t - .11) * 45) : 0); break;
        case 'shriek': ph += T * (1250 - 480 * t + 160 * sin(T * 31 * t)) / R; s[i] = (sin(ph) + .35 * n) * exp(-t * 2.2); break;
        case 'down': ph += T * (420 * exp(-t * 3) + 30) / R; s[i] = (sin(ph) + .6 * n) * exp(-t * 3); break;
        case 'scrape': ph += T * (140 + 90 * sin(T * 3.1 * t) + 60 * n) / R; s[i] = (sin(ph) * abs(sin(T * 7 * t)) + .5 * n) * sin(PI * t / 1.5); break;
        case 'charge': ph += T * (55 + 620 * t * t) / R; s[i] = (sin(ph) + .4 * sin(ph * 2.01)) * (.15 + t); break;
        case 'blast': s[i] = 2.4 * n * exp(-t * 2.4) + .9 * sin(T * 37 * t) * exp(-t * .8); break;
        case 'rumble': s[i] = 5 * n * sin(PI * t / 8) + .2 * sin(T * 31 * t) * sin(PI * t / 8); break;
        case 'impact': s[i] = 1.2 * n * exp(-t * 9) + .6 * sin(T * 46 * t) * exp(-t * 3); break;
        case 'scan': s[i] = sin(T * 940 * t) * exp(-(t % .4) * 14) * exp(-t * 1.2); break;
        case 'gust': ph += (n - ph) * (.02 + .05 * sin(PI * t / 8) ** 2); s[i] = (6 * ph + .12 * sin(T * (310 + 14 * sin(t * 2.3)) * t)) * sin(PI * t / 8); break;
        case 'steam': s[i] = n * (t < .25 ? t * 4 : exp(-(t - .25) * 1.6)) + .5 * sin(T * 52 * t) * exp(-t * 2); break;
        case 'tide': s[i] = (4 * n + .5 * sin(T * 44 * t)) * sin(PI * t / 7) * (.7 + .3 * sin(T * .9 * t)); break;
        case 'switch': s[i] = 2 * n * exp(-t * 60) + sin(T * 92 * t) * exp(-t * 6) + (t > .35 ? 1.4 * sin(T * 47 * t) * exp(-(t - .35) * 3) : 0); break;
        case 'bolt': for (const a of [0, .21, .33]) if (t > a) s[i] += (sin(T * (1140 + 900 * a) * (t - a)) + .6 * sin(T * 2870 * (t - a)) + .4 * n) * exp(-(t - a) * 22) * (1 - 2 * a); break;
        case 'bell': for (const [k, a] of [[1, 1], [2.02, .7], [2.41, .6], [3.13, .4], [5.21, .3]]) s[i] += a * sin(T * 196 * k * t) * exp(-t * (.55 + .5 * k)); s[i] += .5 * n * exp(-t * 70); break;
        case 'rest': for (const h of [110, 164.8, 220, 261.6]) s[i] += sin(T * h * t + .4 * sin(T * .21 * t)) * sin(PI * t / 14) * .25;
      }
    }
    const low = a => { let y = 0; for (let i = 0; i < s.length; i++) s[i] = y += (s[i] - y) * a; }, echo = (d, f) => { d = d * R | 0; for (let i = d; i < s.length; i++) s[i] += s[i - d] * f; };
    ({ step() { low(.18); echo(.13, .25); }, click() { echo(.17, .35); }, shriek() { echo(.23, .45); }, down() { low(.3); echo(.2, .4); }, scrape() { low(.2); echo(.19, .4); }, blast() { low(.12); echo(.61, .55); echo(.23, .3); }, rumble() { low(.02); low(.05); }, impact() { low(.05); echo(.47, .6); }, steam() { low(.45); echo(.31, .3); }, tide() { low(.06); low(.12); }, switch() { low(.35); echo(.41, .45); }, bolt() { echo(.27, .4); }, bell() { echo(.53, .3); } })[name]?.();
    const f = s.length / 10; for (let i = 0; i < s.length; i++) s[i] *= Math.min(1, (s.length - 1 - i) / f, i / 60);
    return this.buffer(s, .85);
  }
  /** Recordings from voices.js: spoken lines, and any sounds that replace the made-up ones. */
  async load() {
    if (!this.ctx || !window.CLIPS || this.loaded) return; this.loaded = true; this.voices = {};
    const bring = async (from, to) => { for (const k in from) try { to[k] = await this.ctx.decodeAudioData(Uint8Array.from(atob(from[k]), c => c.charCodeAt(0)).buffer); } catch { /* skip a clip this browser cannot read */ } };
    this.tunes = {}; await bring(CLIPS.sounds, this.cache); await bring(CLIPS.voices, this.voices); await bring(CLIPS.music, this.tunes); const w = this.want; this.want = ''; if (w) this.music(w);
  }
  /** Speaks a line if it has a recording. A new line cuts off the last one. */
  speak(text) {
    try { this.talking?.stop(); } catch { /* already over */ } this.talking = null; if (!this.ctx || !this.voiceOn || !text) return;
    const b = this.voices?.[text.toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '').slice(0, 40)]; if (!b) return;
    const s = this.talking = this.ctx.createBufferSource(), g = this.ctx.createGain(); s.buffer = b; g.gain.value = .95; s.connect(g).connect(this.out); s.start();
  }
  /** Fades to a piece of music, or to silence with ''. Title and chase repeat, the ending plays once. */
  music(name) {
    if (name === this.want) return; this.want = name; if (!this.ctx) return; const t = this.ctx.currentTime, old = this.tune;
    if (old) { old.g.gain.cancelScheduledValues(t); old.g.gain.setValueAtTime(old.g.gain.value, t); old.g.gain.linearRampToValueAtTime(0, t + 3); old.s.stop(t + 3.1); this.tune = null; }
    const b = name && this.musicOn && this.tunes?.[name]; if (!b) return;
    const s = this.ctx.createBufferSource(), g = this.ctx.createGain(); s.buffer = b; s.loop = name !== 'ending'; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(name === 'chase' ? .42 : .55, t + (name === 'chase' ? .8 : 3)); s.connect(g).connect(this.out); s.start(); this.tune = { s, g };
  }
  play(name, volume = 1, pan = 0) {
    if (!this.ctx || volume < .005) return;
    const src = this.ctx.createBufferSource(), g = this.ctx.createGain(); src.buffer = this.cache[name] ||= this.make(name); g.gain.value = volume;
    let end = src.connect(g); if (pan && this.ctx.createStereoPanner) { const p = this.ctx.createStereoPanner(); p.pan.value = clamp(pan, -1, 1); end = g.connect(p); }
    end.connect(this.out); src.start();
  }
  at(name, p, volume, radius) {
    const e = this.ear, d = dist3(e.p, p), a = Math.atan2(p.y - e.p.y, p.x - e.p.x) - e.yaw * D2R;
    this.play(name, volume * clamp(1 - (d - 150) / radius, 0, 1) ** 1.6, d > 200 ? Math.sin(a) * .8 : 0);
  }
}
