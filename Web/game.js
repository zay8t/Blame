// The game: player, enemies, partners, acts, menus, controls and camera.
// Rules and numbers follow the Unreal version (Source/Blame). Distances are in centimetres.
'use strict';
{
const $ = id => document.getElementById(id);
const TOUCH = matchMedia('(pointer:coarse)').matches || 'ontouchstart' in window; document.body.classList.toggle('touch', TOUCH);
const fwd = yaw => V(Math.cos(yaw * D2R), Math.sin(yaw * D2R));
const yawTo = (a, b) => Math.atan2(b.y - a.y, b.x - a.x) / D2R;
const turnTo = (from, to, t) => from + ((((to - from) % 360) + 540) % 360 - 180) * clamp(t, 0, 1);

// ------------------------------------------------------------ saved progress and settings
const KEY = 'blame-save-1';
const save = Object.assign({ has: false, act: 0, rest: -1, high: 0, volume: 8, voice: true, tune: true, level: 1, keys: {}, look: 5, bright: 5, buzz: true, invert: false, detail: TOUCH ? 1 : 2 }, (() => { try { return JSON.parse(localStorage.getItem(KEY)) || {}; } catch { return {}; } })());
save.act = clamp(save.act | 0, 0, ACTS.length - 1); save.high = clamp(save.high | 0, 0, ACTS.length - 1); if (!save.has && save.high === 5) save.high = 6;   // finished when the game had six acts
// Older saves used true and false for the single rest point.
save.rest = save.rest === true ? 0 : save.rest === false ? -1 : save.rest | 0; save.level = clamp(save.level | 0, 0, 2); if (!Array.isArray(save.records)) save.records = []; ACTS.forEach((_, i) => { save.records[i] |= 0; }); if (!Array.isArray(save.best)) save.best = []; if (!Array.isArray(save.marks)) save.marks = []; if (!save.keys || typeof save.keys !== 'object') save.keys = {};
const write = () => { try { localStorage.setItem(KEY, JSON.stringify(save)); } catch { /* private window: play on without saving */ } };

// Difficulty: how fast enemies notice you, how fast they chase, charges, and seconds to regain a charge when empty.
const LEVELS = [{ name: 'Easy', notice: .6, chase: .88, charges: 4, trickle: 30 }, { name: 'Normal', notice: 1, chase: 1, charges: 3, trickle: 45 }, { name: 'Hard', notice: 1.35, chase: 1.06, charges: 2, trickle: 60 }];
// What the player can carry down the endless descent: name, text and the most of each. One is chosen after each floor. Matches EFind in CityGameMode.h.
const FINDS = { boots: ['Wrapped boots', 'Your steps carry less far', 2], satchel: ['Deep satchel', 'One more ash flask after every rest', 2], cell: ['Spare cell', 'The emitter holds one more charge', 1], coil: ['Quick coil', 'The emitter charges a third faster', 1],
  sink: ['Heat sink', 'Each shot strains you less', 1], braces: ['Knee braces', 'You run an eighth faster', 1], cloth: ['Grey cloth', 'They take longer to notice you', 2], heart: ['Spare heart', 'Two more lives', 99], ear: ['Long ear', 'A listening horn lasts twice as long', 1], soot: ['Soot coat', 'Broken lamps hide you better', 1] };
let held = {}, offered = []; const has = f => deep ? held[f] || 0 : 0, stepNoise = () => .75 ** has('boots'), chargeTime = () => has('coil') ? 1.05 : 1.4;
// From the second floor of the descent on, each floor sets a dare. Keep it and choose two finds. Text, and whether it still holds. The order and numbers match DareInfo in CityGameMode.cpp.
const DARES = [['Let nothing chase you', () => !tale.chases], ['Fire only to open the way', () => !tale.waste], ['Do not be caught, and do not fall', () => !tale.deaths.length], ['Do not stop to rest', () => !tale.rests], ['Ring two bells', () => tale.bells > 1], ['Put out three lamps', () => tale.lamps > 2]];
let dare = -1, dareTold = 0, second = false;      // dareTold: 0 not yet, 1 told, 2 lost and told
const RING = 4, countDare = () => dare === RING ? `${tale.bells} of 2.` : `${tale.lamps} of 3.`, dareLine = () => dare < 0 ? '' : `Dare: ${DARES[dare][0].toLowerCase()}. ` + (DARES[dare][1]() ? 'Kept so far.' : dare >= RING ? countDare() : 'Lost.');
function tickDare() {
  if (dare < 0 || !toldIntro || lineT > 0) return;
  if (!dareTold) { dareTold = 1; say(`A dare: ${DARES[dare][0].toLowerCase()}. Keep it and take two things down.`, 6); } else if (dareTold === 1 && dare < RING && !DARES[dare][1]()) { dareTold = 2; say('The dare is lost.', 3); }
}
function offerFinds(salt = 1) { const roll = dice(salt); offered = Object.keys(FINDS).filter(f => (held[f] || 0) < FINDS[f][2]); while (offered.length > 3) offered.splice(roll() * offered.length | 0, 1); open('finds'); document.exitPointerLock?.(); clearKeys(); }
function takeFind(f) { held[f] = (held[f] || 0) + 1; if (f === 'heart') lives += 2; sound.play('rest', .7); if (second) { second = false; offerFinds(3); } else descend(); }
const listFinds = () => Object.keys(FINDS).filter(f => has(f)).map(f => FINDS[f][0] + (has(f) > 1 ? ' x' + has(f) : '')).join(',  ');
const deeper = () => ({ ...LEVELS[save.level], charges: LEVELS[save.level].charges + has('cell'), notice: LEVELS[save.level].notice * Math.min(1 + .06 * (floor - 1), 1.6) * .85 ** has('cloth'), chase: LEVELS[save.level].chase * Math.min(1 + .01 * (floor - 1), 1.1) });
let day = 0, metDrop = false, deep = null, floor = 1, lives = 0, over = false;      // the endless descent
const L = () => deep ? deeper() : LEVELS[save.level];
// Caught again and again from the same place to rest: outside Hard and the descent, they notice a little slower each time. The numbers match GetMercy in CityGameMode.cpp.
let streak = 0; const mercy = () => deep || save.level > 1 ? 1 : 1 - .12 * clamp(streak - 1, 0, 4);

// ------------------------------------------------------------ scene
const FOG = 0x59636c;
const gl = new THREE.WebGLRenderer({ canvas: $('view'), antialias: !TOUCH, powerPreference: 'high-performance' });
gl.toneMapping = THREE.ACESFilmicToneMapping;
const scene = new THREE.Scene(); scene.background = new THREE.Color(FOG); scene.fog = new THREE.FogExp2(FOG, (TOUCH ? .00012 : .0001));
const cam = new THREE.PerspectiveCamera(56, 1, 12, 60000);
const dome = new THREE.HemisphereLight(0xc4d2de, 0x2a2f34, 1.5); scene.add(dome);
const sky = new THREE.DirectionalLight(0xd2e0ec, 1.8); sky.position.set(.45, 1, .5); scene.add(sky);
let LAMP = 4300, pool = Array.from({ length: 4 }, () => { const l = new THREE.PointLight(0xdcebf8, 0, 2600, 1.15); scene.add(l); return l; });
const suns = new FX.sun(scene, sky);
const flash = new THREE.PointLight(0xffffff, 0, 7000, 1); scene.add(flash);
const beam = new THREE.Group(); for (const [w, o] of [[14, 1], [44, .35], [120, .12]]) { const m = new THREE.Mesh(new THREE.CylinderGeometry(w / 2, w / 2, 1, 10, 1, true).rotateX(Math.PI / 2), new THREE.MeshBasicMaterial({ color: 0xffffff, transparent: true, opacity: o, blending: THREE.AdditiveBlending, depthWrite: false, fog: false, side: THREE.DoubleSide })); m.userData.o = o; beam.add(m); }
beam.visible = false; scene.add(beam);
const glowBar = (w, h) => { const m = new THREE.Mesh(SHAPES.cube, new THREE.MeshBasicMaterial({ color: 0xffffff, fog: true })); m.scale.set(w, h, h); return m; };

let scaleNow = 1, pipe = null;
/** High and Ultra detail use effects.js. If the graphics card cannot, the game falls back to Medium. */
function setEffects() {
  City.plain = !save.detail; const want = Math.max(0, save.detail - 1), was = FX.level;
  try { if (want && !pipe) { if (!gl.capabilities.isWebGL2 || !gl.extensions.has('EXT_color_buffer_float')) throw 0; pipe = new FX.Pipeline(gl, scene, cam, suns); } FX.level = want; } catch { FX.level = 0; save.detail = Math.min(save.detail, 1); }
  gl.shadowMap.enabled = !!FX.level; gl.shadowMap.type = THREE.PCFSoftShadowMap; suns.set(!!FX.level);
  if (!!was !== !!FX.level) { Unit.safeguard = Unit.silicon = Unit.sentry = Unit.listener = Moth.skin = null; if (city) { city.restyle(); light(); if (phase === 'title') { buildAct(actNo); title(); } } }
}
const puffs = [];                             // smoke from blasts: {p, t}
let drip = 0, hot = 0;
/** Tells the renderer where the smoke, heat and water are. */
function drawEffects(dt) {
  const here = toThree(P.p), near = p => dist2(p, P.p), vents = city.stoves.filter(p => near(p) < 5000).sort((a, b) => near(a) - near(b)).slice(0, 3);
  if ((drip -= dt) <= 0) { drip = rand(.12, .5); pipe.splash(new THREE.Vector3(here.x + rand(-700, 700), 0, here.z + rand(-700, 700)), 16, .35); }
  for (const u of units) { const d = near(u.p); if (d < 900 && (u.wade = (u.wade || 0) + dt * Math.min(1, dist2(u.p, u.wadeAt || u.p) * 60)) > .28) { u.wade = 0; pipe.splash(toThree(u.p), 26, .5); } u.wadeAt = V(u.p.x, u.p.y); }
  for (let i = puffs.length; i--;) if ((puffs[i].t += dt) > 7) puffs.splice(i, 1);
  pipe.smoke = [...vents.map(p => ({ p: toThree(add(p, V(0, 0, 248))), r: 16, d: 2.4 })), ...puffs.slice(-3).map(s => ({ p: toThree(add(s.p, V(0, 0, 30 + s.t * 22))), r: 130 + 190 * Math.sqrt(s.t), d: 1.5 * clamp(1 - s.t / 7, 0, 1), ball: true }))];
  hot = P.charge > 0 || P.beamT > 0 ? 1 : Math.max(0, hot - dt * .35);
  pipe.haze = [...vents.slice(0, 2).map(p => ({ p: toThree(add(p, V(0, 0, 125))), r: 95 }))]; if (hot > .02) pipe.haze.push({ p: toThree(add(gunAt(), V(0, 0, 24))), r: 95 * hot });
  FX.u.fxLamp.value.copy(pool[0].position); FX.u.fxLampPower.value = pool[0].intensity;
  const env = pipe.surroundings(here); if (env) { envNow = env; } if (envNow) for (const u of [...units.map(u => u.node), partner?.fig.root.node, P.gun]) u?.traverse(o => { const m = o.material; if (m?.isMeshPhysicalMaterial && m.envMap !== envNow) { const first = !m.envMap; m.envMap = envNow; if (first) m.needsUpdate = true; } });
  pipe.render({ dt, player: here, hidden: [], movers: [P.fig.root.node, P.gun, ...units.map(u => u.node), partner?.fig.root.node].filter(o => o?.visible), lamps: pool, shaft: .00016 * act().look.haze / Math.max(1, act().look.haze) ** 3 });      // the bright acts have bright fog already
}
let envNow = null;
function resize() {
  const w = innerWidth, h = innerHeight; gl.setPixelRatio(Math.min(devicePixelRatio || 1, [1, 1.5, 1.5, 2][save.detail]) * scaleNow);
  gl.setSize(w, h, false); cam.aspect = w / h; cam.fov = w < h ? 74 : 56; cam.updateProjectionMatrix();
}
addEventListener('resize', resize);
const sound = new Sound();
function applySettings() { sound.voiceOn = save.voice; if (sound.musicOn !== save.tune) { sound.musicOn = save.tune; const w = sound.want; sound.want = '-'; sound.music(w); } if (!save.voice) sound.speak(''); sound.setVolume(save.volume / 10); setEffects(); gl.toneMappingExposure = 1.6 * 2 ** ((save.bright - 5) * .3); resize(); }

// ------------------------------------------------------------ state
let city, units = [], people = [], partner = null, actNo = 0;
let phase = 'title', page = 'main', parent = 'main', pick = 0;
let line = '', lineT = 0, phaseT = 0, cardT = 0, fade = 1, blink = 0, impactT = 12, reinforceT = 0;
let atRest = -1, partnerSaved = false, hunterOut = false, toldIntro = false, prompt = '', lastBlast = V();
let startSpot, rests = [], edgeSpot, camPos = null, scene3 = null;
const nearRest = () => rests.reduce((b, p) => dist2(p, P.p) < dist2(b, P.p) ? p : b, rests[0] || startSpot);
const act = () => deep || ACTS[actNo], playing = () => phase === 'playing' && page === '';
const say = (t, s) => { line = t; lineT = s; sound.speak(t); };

// ------------------------------------------------------------ player
const P = {
  p: V(), v: V(), z: 0, yaw: 0, look: { yaw: 0, pitch: -6 }, sneak: false, ground: true, charges: 3, charge: 0, strain: 0, out: 0, trickle: 0, step: 0, scan: 0, beamT: 0,
  a: V(), b: V(), fig: new Figure('wanderer', .05), gun: new THREE.Group(), bars: [], arm: 430,
};
{
  P.bolt = new THREE.Mesh(new THREE.CylinderGeometry(2.5, 2.5, 13, 6), metalMat(.6)); P.bolt.visible = false; scene.add(P.bolt);
  scene.add(P.fig.root.node, P.gun);
  P.gun.add(new THREE.Mesh(part('emitter'), FX.paint(.16, Tex.metal)));
  for (let i = 0; i < 5; i++) { const b = glowBar(3.4, 1.7); b.position.set(0, 14.9, 11 - 5.4 * i); P.gun.add(b); P.bars.push(b); }
}
const eyeOf = () => add(P.p, V(0, 0, P.sneak ? 85 : 160)), midOf = () => add(P.p, V(0, 0, P.sneak ? 50 : 90));
const canAct = () => playing() && P.out <= 0;
function refill() { P.charges = L().charges; P.flasks = 2 + has('satchel'); P.strain = 0; P.trickle = 0; }
function revive(at) { refill(); Object.assign(P, { p: V(at.x, at.y, 0), v: V(), z: 0, yaw: 0, sneak: false, ground: true, charge: 0, out: 0, beamT: 0, wait: 0, fly: null }); P.bolt.visible = false; P.look = { yaw: 0, pitch: -6 }; keys.fire = false; camPos = null; }
function noise(at, r) { if (city.isPocket(at) && r < 3000) return; if (r < 2500 && city.roaring(at)) r *= .35; units.forEach(u => u.hear(at, r)); }

/** A thrown bolt makes a sound where it lands. Everything near goes to look there. */
function toss() {
  if (!canAct() || P.wait > 0 || P.charge > 0) return; launch(false); note('throws');
}
/** Ash hides whatever is behind it from eyes. Things that listen or feel the floor do not care. */
function tossAsh() {
  if (!canAct() || !P.flasks || P.fly || P.wait > 3.4 || P.charge > 0) return; const w = Math.max(P.wait, .6); launch(true); P.wait = w; P.flasks--; note('ash'); say(P.flasks ? 'One flask left.' : 'That was the last flask.', 2);
}
function launch(ash) {
  P.wait = 4; P.fig.play('Throw', { from: .42, to: .95, speed: 1.5, upper: true, quick: .06 }); const y = P.look.yaw * D2R, q = clamp(P.look.pitch, -30, 50) * D2R;
  P.fly = { ash, p: add(P.p, V(0, 0, P.sneak ? 95 : 150)), v: V(Math.cos(y) * Math.cos(q) * 1050, Math.sin(y) * Math.cos(q) * 1050, Math.sin(q) * 1050 + 300) }; P.bolt.visible = true;
}
function tickBolt(dt) {
  P.wait -= dt; const b = P.fly; if (!b) return; b.v.z -= 980 * dt;
  for (let i = 0; i < 4 && P.fly; i++) {
    const to = add(b.p, b.v, dt / 4);
    const lamp = !b.ash && city.breakLamp(b.p, to); if (lamp) { P.fly = null; P.bolt.visible = false; sound.at('bolt', lamp.head, 1, 4000); noise(lamp.head, 1500); lampOut(); break; }
    if (city.solid(to)) { P.fly = null; P.bolt.visible = false; city.burst(b.p, 3, 140); if (b.ash) { sound.at('steam', b.p, .6, 3000); addAsh(b.p); noise(b.p, 600); } else { sound.at('bolt', b.p, .9, 4000); noise(b.p, 1500); } } else if (to.z < -3000) { P.fly = null; P.bolt.visible = false; } else b.p = to;
  }
  P.bolt.position.copy(toThree(b.p)); P.bolt.rotation.set(b.p.x * .03, 0, b.p.z * .05);
}
// Clouds of ash. The numbers match AddAsh in CityGenerator.cpp.
const ASH = { life: 11, r: 380 }, ashes = [];
const ashSize = a => ASH.r * clamp(Math.min(a.t / .5, (ASH.life - a.t) / 2), 0, 1);
function addAsh(p) {
  const mat = new THREE.SpriteMaterial({ map: City.soot(), color: 0x4d5259, transparent: true, depthWrite: false, opacity: .8 }), balls = Array.from({ length: 9 }, (_, i) => { const s = new THREE.Sprite(mat); scene.add(s); return s; });
  ashes.push({ p: V(p.x, p.y, Math.max(p.z, 0) + 120), t: 0, mat, balls });
}
function tickAsh(dt) {
  for (let i = ashes.length; i--;) {
    const a = ashes[i]; a.t += dt; const r = ashSize(a);
    if (a.t >= ASH.life) { clearAsh(i); continue; }
    a.balls.forEach((b, k) => { const w = k * 2.4 + a.t * .15, h = r * (k ? .5 : 0); b.position.copy(toThree(add(a.p, V(Math.cos(w) * h, Math.sin(w) * h, (k % 3) * .22 * r)))); b.scale.setScalar(Math.max(1, r * 1.7)); });
  }
}
function clearAsh(i) { const a = ashes[i]; a.balls.forEach(b => b.removeFromParent()); a.mat.dispose(); ashes.splice(i, 1); }
/** True if a cloud of ash hides b from a. */
const ashBetween = (a, b) => ashes.some(c => { const w = V(b.x - a.x, b.y - a.y, b.z - a.z), q = clamp(((c.p.x - a.x) * w.x + (c.p.y - a.y) * w.y + (c.p.z - a.z) * w.z) / Math.max(1, w.x * w.x + w.y * w.y + w.z * w.z), 0, 1); return dist3(add(a, w, q), c.p) < ashSize(c); });
function tickPlayer(dt) {
  tickBolt(dt);
  P.scan -= dt; P.strain = Math.max(0, P.strain - .01 * dt); if (P.out > 0) P.out -= dt;
  if (!P.charges && playing() && (P.trickle += dt) >= L().trickle) { P.trickle = 0; P.charges = 1; }
  let mx = 0, my = 0, run = keys.run;
  if (canAct()) {
    mx = (keys.up ? 1 : 0) - (keys.down ? 1 : 0); my = (keys.right ? 1 : 0) - (keys.left ? 1 : 0);
    if (stick.on) { mx = -stick.y; my = stick.x; run = run || (stick.far && !P.sneak); }
    const L = Math.hypot(mx, my); if (L > 1) { mx /= L; my /= L; }
  }
  if (run && P.sneak && keys.run) P.sneak = false;
  const charging = keys.fire && canAct() && P.charges > 0 && P.beamT <= 0;
  const flood = city.flood(P.p), top = (charging ? 120 : P.sneak ? 160 : run ? (has('braces') ? 672 : 600) : 300) * (P.sneak ? 1 : mix(1, .6, flood)), f = fwd(P.look.yaw), r = V(-f.y, f.x), grip = P.ground ? 9 : 1.6;
  P.v.x = ease(P.v.x, (f.x * mx + r.x * my) * top, dt, grip); P.v.y = ease(P.v.y, (f.y * mx + r.y * my) * top, dt, grip);
  const speed = Math.hypot(P.v.x, P.v.y);
  P.p.x += P.v.x * dt; P.p.y += (P.v.y + (playing() ? city.gust(P.p, P.sneak) : 0)) * dt;
  P.z -= 980 * dt; P.p.z += P.z * dt;
  const was = P.ground; P.ground = false;
  if (P.p.z <= 0 && P.p.z > -45 && P.z <= 0 && city.ground(P.p)) {
    if (!was && P.z < -260) { sound.at('step', P.p, .8, 1800); noise(P.p, 1000 * stepNoise()); }
    P.p.z = 0; P.z = 0; P.ground = true;
  }
  city.collide(P.p, 34);
  if (P.beamT > 0) P.yaw = turnTo(P.yaw, P.look.yaw, dt * 14); else if (speed > 20 && !charging) P.yaw = turnTo(P.yaw, Math.atan2(P.v.y, P.v.x) / D2R, dt * 11);
  if (P.ground && speed > 25 && playing()) {
    P.step += speed * dt; const fast = speed > 400;
    if (P.step > (P.sneak ? 95 : fast ? 190 : 135)) { P.step = 0; if (flood > .3) sound.play('tide', .05); if (FX.level) pipe.splash(toThree(P.p), fast ? 42 : 28, P.sneak ? .3 : fast ? 1 : .65); sound.play('step', P.sneak ? .07 : fast ? .55 : .22); noise(P.p, stepNoise() * (P.sneak ? 120 : (fast ? 1500 : 550) * mix(1, 1.6, flood))); }
  }
  if (charging) {
    if (!P.charge) sound.play('charge', .7);
    P.yaw = turnTo(P.yaw, P.look.yaw, dt * 14); if ((P.charge += dt) >= chargeTime()) shoot();
  } else P.charge = 0;
  if (P.p.z < -1200) lose('fell');
}
let metDark = false, toldLamp = false;
function lampOut() { tale.lamps++; if (!metDark) { metDark = true; say('It is dark here now. They see less in the dark.', 4.5); } }
function shoot() {
  note('shots');
  P.charge = 0; keys.fire = false; P.charges--; P.trickle = 0;
  const y = P.look.yaw * D2R, q = P.look.pitch * D2R, look = V(Math.cos(y) * Math.cos(q), Math.sin(y) * Math.cos(q), Math.sin(q)), from = camUE;
  let aim = add(from, look, 9000); for (let d = 60; d < 9000; d += 25) { const p = add(from, look, d); if (city.solid(p)) { aim = p; break; } }
  P.a = gunAt(); let d = V(aim.x - P.a.x, aim.y - P.a.y, aim.z - P.a.z); const L = Math.hypot(d.x, d.y, d.z) || 1; d = V(d.x / L, d.y / L, d.z / L);
  if (d.x * look.x + d.y * look.y + d.z * look.z < .3) d = look;
  P.b = fireBeam(P.a, d); P.beamT = .9; P.v.x -= d.x * 280; P.v.y -= d.y * 280;
  if ((P.strain += has('sink') ? .36 : .6) >= 1) { P.strain = .4; P.out = 5; say('...', 5); }
}
const tmpV = new THREE.Vector3(); let camUE = V();
function gunAt() { P.gun.getWorldPosition(tmpV); return V(-tmpV.z, tmpV.x, tmpV.y); }
function fireBeam(a, d) {
  buzz(260); const b = city.carve(a, d, 9000); if (city.breakLamp(a, b)) lampOut(); if (!city.cutSeal) tale.waste++; sound.play('blast', 1); puffs.push({ p: add(a, d, 140), t: 0 }, { p: V(b.x, b.y, Math.max(60, b.z)), t: 0 }); if (FX.level) pipe.splash(toThree(a), 260, 1.6);
  units = units.filter(u => {
    const c = add(u.p, V(0, 0, 140)), ab = V(b.x - a.x, b.y - a.y, b.z - a.z), t = clamp(((c.x - a.x) * ab.x + (c.y - a.y) * ab.y + (c.z - a.z) * ab.z) / (ab.x ** 2 + ab.y ** 2 + ab.z ** 2 || 1), 0, 1);
    return dist3(c, add(a, ab, t)) >= 170 || u.hit();
  });
  moths.forEach(m => m.on && m.scatter());
  lastBlast = V(a.x, a.y); noise(lastBlast, 7000); reinforceT = 20; return b;
}

// ------------------------------------------------------------ enemies
class Unit {
  constructor(kind, a, b = a) {
    Object.assign(this, { kind, a, b, p: V(a.x, a.y), yaw: kind === 'silicon' ? rand(0, 360) : 0, state: 'patrol', last: a, path: [], alert: 0, t: 0, unseen: 0, repath: 0, pause: 0, click: rand(.5, 3), stride: 0, toB: true, stun: 0, rise: 0, limbs: [], knees: [], clock: rand(0, 9) });
    if (kind === 'sentry') { this.t = rand(0, 12); this.mid = Unit.facing(a); }
    if (kind === 'hunter') { this.fig = new Figure('hunter', .7, 1.28); this.node = this.fig.root.node; this.set('chase'); }
    else this.build();
    this.eye = glowBar(kind === 'safeguard' ? 18 : 12, 2.6); this.eye.material.fog = false; scene.add(this.node, this.eye);
  }
  /** A sentry watches the way with the longest view. */
  static facing(a) {
    const [r, c] = city.cellAt(a); let best = -1, yaw = 0;
    [[1, 0, 0], [-1, 0, 180], [0, 1, 90], [0, -1, -90]].forEach(([x, y, to]) => { let n = 0; while (n < 7 && city.get(r + x * (n + 1), c + y * (n + 1)) && !city.get(r + x * (n + 1), c + y * (n + 1)).wall) n++; if (n > best) { best = n; yaw = to; } }); return yaw;
  }
  build() {
    if (this.kind === 'sentry') {
      const root = new Joint(null), shell = (Unit.sentry ||= armourMat(.2)); this.node = root.node; root.wear('sentry_base', shell); this.trunk = new Joint(root, 0, 0, 262).wear('sentry_head', shell);
      const cone = new THREE.Mesh(Unit.ray ||= new THREE.ConeGeometry(.56, 1, 20, 1, true).translate(0, -.5, 0).rotateX(Math.PI / 2 - .13), new THREE.MeshBasicMaterial({ color: 0xdcebf8, transparent: true, opacity: .05, blending: THREE.AdditiveBlending, depthWrite: false, fog: false, side: THREE.DoubleSide }));
      cone.scale.setScalar(1500); cone.position.z = -30; this.trunk.node.add(cone); this.cone = cone; return;
    }
    if (this.kind === 'listener') {
      const root = new Joint(null), T = this.trunk = new Joint(root), M = Unit.listener ||= { core: plainMat(.045), shell: armourMat(.13) }; this.node = root.node; T.wear('listener_core', M.core).wear('listener_horn', M.shell);
      for (const at of [[18, 34, 180], [18, -34, 180], [-26, 34, 180], [-26, -34, 180]]) { const h = new Joint(T, ...at).wear('guard_upper', M.shell); this.limbs.push(h); this.knees.push(new Joint(h, 0, 0, -92).wear('guard_lower', M.shell)); } return;
    }
    const si = this.kind === 'silicon', root = new Joint(null), T = this.trunk = new Joint(root); this.node = root.node;
    const M = Unit[this.kind] ||= si ? { core: plainMat(.07), shell: armourMat(.26) } : { core: plainMat(.09), shell: armourMat(.66) }, [core, shell, upper, lower] = si ? ['silicon_core', 'silicon_shards', 'silicon_upper', 'silicon_lower'] : ['guard_core', 'guard_shell', 'guard_upper', 'guard_lower'];
    T.wear(core, M.core).wear(shell, M.shell);
    const hips = si ? [0, 1, 2, 3, 4, 5].map(i => [40 - 38 * (i >> 1), (i % 2 ? 1 : -1) * 30, 78]) : [[12, 30, 180], [12, -30, 180], [-12, 26, 180], [-12, -26, 180]];
    for (const at of hips) { const h = new Joint(T, ...at).wear(upper, M.shell); this.limbs.push(h); this.knees.push(new Joint(h, 0, 0, si ? 64 : -92).wear(lower, M.shell)); }
  }
  gone() { this.node.removeFromParent(); this.eye.removeFromParent(); this.eye.material.dispose(); }
  get asleep() { return this.kind === 'silicon' && this.state === 'patrol'; }
  set(s) {
    if (s === this.state) return;
    if ((s === 'wary' && this.kind === 'silicon') || (s === 'chase' && this.kind === 'listener')) sound.at('scrape', this.p, 1, 3500);
    if (s === 'chase' && this.kind !== 'silicon' && this.kind !== 'listener' && this.kind !== 'sentry') sound.at('shriek', this.p, 1, 5000);
    if (s === 'chase' && this.kind !== 'hunter') tale.chases++;      // the hunter always knows the way
    this.state = s; this.t = this.unseen = this.repath = 0; this.pause = s === 'wary' ? .7 : 0; this.path = [];
  }
  hear(at, r) {
    r *= city.hearing(); const d = dist2(at, this.p); if (this.kind === 'hunter' || this.kind === 'sentry') return;
    if (this.kind === 'listener') {
      const reach = Math.min(r * 1.7, 7000); if (d >= reach) return; this.last = V(at.x, at.y);
      // One far sound makes it turn. A second, or a close one, makes it run.
      if (this.state === 'chase') { this.t = 0; this.repath = Math.min(this.repath, .05); } else this.set(this.state !== 'patrol' || d < reach * .45 ? 'chase' : 'wary'); return;
    }
    if (this.kind === 'silicon') { if (this.state === 'patrol' && d < Math.min(r * 1.4, 2600)) { this.last = at; this.set('wary'); } return; }
    if (this.state !== 'chase' && d < r) this.look(at);
  }
  look(at) { this.last = V(at.x, at.y); this.alert = Math.max(this.alert, .4); if (this.state === 'wary') { this.t = 0; this.go(at); } else this.set('wary'); }
  /** Something clattered over there. It forgets the player and goes to look. */
  distract(at) { this.alert = 0; this.state = 'patrol'; this.set('wary'); this.last = at; }
  hit() { if (this.kind === 'hunter') { this.stun = 8; sound.at('down', this.p, 1, 4000); return true; } this.destroy(); return false; }
  destroy() { sound.at('down', this.p, 1, 4000); city.burst(add(this.p, V(0, 0, 150)), 30, 700); this.gone(); }
  sees(at, low, top) {
    if (city.isPocket(at)) return false;
    const e = add(this.p, V(0, 0, 262)), d = dist3(e, at); if (d > (low ? 1500 : this.kind === 'sentry' ? 2300 : 2600) * city.sight(low) * (city.isDark(at) ? has('soot') ? .4 : .55 : 1)) return false;
    if (d > 300 && ashBetween(e, at)) return false;
    const f = fwd(this.yaw), L = dist2(at, this.p) || 1;
    if (this.state !== 'chase' && ((at.x - this.p.x) * f.x + (at.y - this.p.y) * f.y) / L < (this.kind === 'sentry' ? .85 : .35) && d > 300) return false;
    return !city.blocked(e, at) || !city.blocked(e, add(at, V(0, 0, top)));
  }
  go(to) { this.path = city.path(this.p, to) || []; }
  move(speed, dt) {
    if (!this.path.length) return true;
    const n = this.path[0], L = dist2(this.p, n), y = yawTo(this.p, n);
    if (L > .1) this.yaw = turnTo(this.yaw, y, dt * 6);
    const mine = city.cellAt(this.p), next = city.cellAt(add(this.p, fwd(y), 160));
    if (!city.walkable(...next) && (next[0] !== mine[0] || next[1] !== mine[1])) {
      const c = city.pos(...mine); dist2(this.p, c) > 10 && dist2(n, c) > 1 ? this.path.unshift(c) : this.path = []; return false;
    }
    const s = Math.min(L, speed * dt); if (L > 0) { this.p.x += (n.x - this.p.x) / L * s; this.p.y += (n.y - this.p.y) / L * s; }
    if (dist2(this.p, n) < 5) this.path.shift();
    return !this.path.length;
  }
  rush(at, speed, dt) { const L = dist2(this.p, at), s = Math.min(L, speed * dt); if (L > 1) { this.yaw = yawTo(this.p, at); this.p.x += (at.x - this.p.x) / L * s; this.p.y += (at.y - this.p.y) / L * s; } this.path = []; this.repath = 0; }
  /** Far units stop and are not drawn. They carry on when the player comes near. */
  tick(dt) {
    if (this.kind !== 'hunter' && dist2(this.p, P.p) > 13000) { this.node.visible = this.eye.visible = false; this.alert = 0; if (this.state !== 'patrol') this.set('patrol'); return; }
    const x = this.p.x, y = this.p.y;
    if (playing()) {
      this.t += dt; this.repath -= dt; this.pause -= dt; this[this.kind](dt);
      if ((this.state === 'chase' || (this.kind === 'listener' && this.state === 'search')) && this.stun <= 0 && this.kind !== 'sentry') {
        const touch = q => dist2(q, this.p) < 130 && Math.abs(q.z) < 200 && !city.isPocket(q);
        if (touch(P.p)) lose('caught'); else if (partner?.kind === 'Child' && partner.with && touch(partner.p)) lose('child');
      }
      if ((this.click -= dt) <= 0 && !this.asleep && this.kind !== 'sentry') { this.click = { patrol: 2.6, wary: 1.1, chase: .28, search: .8 }[this.state] * rand(.85, 1.15) * (this.kind === 'hunter' ? 2 : 1); sound.at('click', this.p, this.state === 'chase' ? .9 : .6, 3400); }
    }
    this.pose(Math.hypot(this.p.x - x, this.p.y - y) / dt, dt);
  }
  safeguard(dt) {
    const seeP = this.sees(midOf(), P.sneak, P.sneak ? 35 : 70), kid = partner?.kind === 'Child' && partner.with ? partner : null, seeC = !seeP && kid && this.sees(add(kid.p, V(0, 0, 60)), true, 30);
    const sees = seeP || seeC, prey = seeC ? kid.p : P.p, d = dist2(prey, this.p), low = seeC || P.sneak;
    if (sees) { this.alert = Math.min(1, this.alert + mix(2.4, .4, clamp(d / (low ? 1500 : 2600), 0, 1)) * (low ? .6 : 1) * L().notice * mercy() * dt); this.last = V(prey.x, prey.y); this.unseen = 0; }
    else { this.alert = Math.max(0, this.alert - .2 * dt); this.unseen += dt; }
    if (this.state !== 'chase' && sees && this.alert >= 1) this.set('chase');
    else if ((this.state === 'patrol' || this.state === 'search') && sees && this.alert > .35) this.set('wary');
    if (this.state === 'patrol') {
      const g = this.toB ? this.b : this.a;
      if (this.pause > 0) this.yaw += 40 * Math.sin(this.t * 1.6) * dt;
      else if (!this.path.length && dist2(this.p, g) < 60) { this.toB = !this.toB; this.pause = 2.5; }
      else { if (!this.path.length && this.repath <= 0) { this.repath = 1; this.go(g); } this.move(170, dt); }
    } else if (this.state === 'wary') {
      if (this.pause > 0) this.yaw = turnTo(this.yaw, yawTo(this.p, this.last), dt * 4);
      else { if (this.repath <= 0) { this.repath = 1; this.go(this.last); } if ((this.move(300, dt) && this.t > 1.5) || this.t > 30) this.set('search'); }
    } else if (this.state === 'chase') {
      if (this.repath <= 0) { this.repath = .25; this.go(this.last); }
      if (sees && d < 420) this.rush(this.last, 640 * L().chase, dt);
      else if ((this.move(640 * L().chase, dt) && this.unseen > 1) || this.unseen > 8) this.set('search');
    } else if (this.t > 10) { this.alert = 0; this.set('patrol'); }
    else if (this.move(300, dt) && this.repath <= 0) { this.repath = 1.6; this.go(add(this.last, V(rand(-1100, 1100), rand(-1100, 1100)))); }
  }
  listener(dt) {
    const about = (at, r) => add(at, V(rand(-r, r), rand(-r, r)));
    if (this.state === 'patrol') { if (!this.path.length && this.repath <= 0) { this.repath = rand(5, 10); this.go(about(this.a, 1000)); } this.move(120, dt); }
    else if (this.state === 'wary') {
      if (this.pause > 0) { this.yaw = turnTo(this.yaw, yawTo(this.p, this.last), dt * 5); return; }
      if (this.repath <= 0) { this.repath = 1; this.go(this.last); } if ((this.move(280, dt) && this.t > 1.5) || this.t > 20) this.set('search');
    } else if (this.state === 'chase') { if (this.repath <= 0) { this.repath = .25; this.go(this.last); } if ((this.move(680 * L().chase, dt) && this.t > .4) || this.t > 12) this.set('search'); }
    // It feels around where the sound was. Anyone who stands still further off is safe.
    else if (this.t > 6) this.set('patrol'); else if (this.move(200, dt) && this.repath <= 0) { this.repath = 1.2; this.go(about(this.last, 500)); }
  }
  silicon(dt) {
    const d = dist2(P.p, this.p), open = !city.isPocket(P.p);
    this.rise = ease(this.rise, this.state === 'patrol' && !this.path.length ? 0 : 1, dt, 4);
    if (this.state === 'patrol') {
      if (open && d < (P.sneak ? 170 : 330)) { this.last = V(P.p.x, P.p.y); this.set('wary'); }
      else if (dist2(this.p, this.a) > 60) { if (!this.path.length && this.repath <= 0) { this.repath = 1; this.go(this.a); } this.move(140, dt); }
    } else if (this.state === 'wary') { if (this.t > .9) this.set('chase'); }
    else if (this.state === 'chase') {
      const s = d < 1100 && this.sees(midOf(), false, 40); if (s) this.last = V(P.p.x, P.p.y);
      if (s && d < 420) this.rush(P.p, 720 * L().chase, dt); else { if (this.repath <= 0) { this.repath = .3; this.go(this.last); } this.move(720 * L().chase, dt); }
      if (this.t > 4.5) this.set('search');
    } else if (this.t > 4) this.set('patrol');
  }
  sentry(dt) {
    if (this.state === 'chase') {      // the alarm: it stares, then forgets
      if (this.sees(midOf(), P.sneak, P.sneak ? 35 : 70)) this.last = V(P.p.x, P.p.y); this.yaw = turnTo(this.yaw, yawTo(this.p, this.last), dt * 3); if (this.t > 7) { this.alert = 0; this.set('patrol'); } return;
    }
    if (!this.sees(midOf(), P.sneak, P.sneak ? 35 : 70)) { this.alert = Math.max(0, this.alert - .35 * dt); this.yaw = turnTo(this.yaw, this.mid + 65 * Math.sin(this.t * .45), dt * 3); return; }
    // It stops on what it sees. That pause is the time to get out of the light.
    this.t -= dt; this.last = V(P.p.x, P.p.y); this.alert = Math.min(1, this.alert + .8 * L().notice * mercy() * dt);
    if (this.alert >= 1) { this.set('chase'); sound.at('shriek', this.p, 1, 6000); noise(this.last, 5000); }
  }
  hunter(dt) {
    this.state = 'chase'; if (this.stun > 0) { this.stun -= dt; return; }
    if (dist2(P.p, this.p) < 420 && this.sees(midOf(), P.sneak, 40)) return this.rush(P.p, 520 * L().chase, dt);
    if (this.repath <= 0) { this.repath = .5; this.go(P.p); } this.move(520 * L().chase, dt);
  }
  pose(speed, dt) {
    this.clock += dt; const t = this.clock, near = dist2(this.p, P.p) < 14000; this.node.visible = this.eye.visible = near; if (!near) return;
    let z = 262, x = 28, glow = this.state === 'chase' ? 1 : .22 + .6 * this.alert;
    if (this.fig) { this.fig.animate(speed, this.stun > 0 ? 1 : 0, 0, 0, false, dt); z = this.stun > 0 ? 150 : 212; x = 24; glow = this.stun > 0 ? .08 : 1; }
    else if (this.kind === 'listener') { z = 236; x = 40; glow = this.state === 'chase' ? .7 : 0; }
    else if (this.kind === 'sentry') { x = 31; glow = this.state === 'chase' ? (Math.sin(t * 22) > 0 ? 1 : .3) : .5 + .5 * this.alert; this.cone.material.opacity = .1 * glow; }
    else if (this.kind === 'silicon') {
      const R = this.rise; this.stride += speed * dt * .035; this.trunk.at(0, 0, mix(-44, 6, R) + 2 * Math.sin(t * 1.3)); z = 74 * R; x = 80; glow = R > .2 ? R : 0;
      this.limbs.forEach((l, i) => { const o = i % 2 ? 1 : -1, s = Math.sin(this.stride + (i % 3) * 2.1 + (i % 2) * Math.PI) * Math.min(1, speed / 200); l.turn(0, 26 * s, o * mix(84, 46 - 10 * s, R)); this.knees[i].turn(0, 0, o * mix(25, 116, R)); });
    }
    if (this.kind === 'safeguard' || this.kind === 'listener') {
      this.stride += speed * dt * .022; const sw = Math.min(26, speed * .09);
      this.limbs.forEach((l, i) => { const o = i === 0 || i === 3 ? 0 : Math.PI, up = Math.max(0, Math.cos(this.stride + o)); l.turn(sw * Math.sin(this.stride + o) + sw * .5 * up, 0, i % 2 ? -5 : 5); this.knees[i].turn(-sw * 1.5 * up); });
      this.trunk.at(0, 0, 2.5 * Math.sin(this.stride * 2) + 1.2 * Math.sin(t * .9)).turn(-Math.min(9, speed * .014), this.state === 'search' ? 24 * Math.sin(t * 1.9) : 0);
    }
    this.node.position.copy(toThree(this.p)); this.node.rotation.set(0, -this.yaw * D2R, 0);
    this.eye.position.copy(toThree(add(add(this.p, fwd(this.yaw), x), V(0, 0, z)))); this.eye.rotation.y = -this.yaw * D2R; this.eye.material.color.setScalar(glow); this.eye.visible = glow > 0;
  }
}

// ------------------------------------------------------------ moths
/** A small machine that lives around a lamp. Walk past upright and it follows, chirping, and everything near hears. The numbers match Moth.h. */
class Moth {
  constructor(lamp) {
    const M = Moth.skin ||= armourMat(.16), J = new Joint(null); J.wear('moth_core', M); this.root = J; this.wings = ['l', 'r'].map(s => new Joint(J).wear('moth_wing_' + s, M));
    this.lamp = lamp; this.p = V(lamp.x, lamp.y, lamp.z); this.clock = Math.abs(lamp.x + lamp.y * 3) % 100; this.chirp = this.quiet = this.shy = this.yaw = 0; this.on = false; J.node.position.copy(toThree(this.p)); scene.add(J.node);
  }
  scatter() { this.on = false; this.shy = 18; this.quiet = 0; }
  gone() { this.root.node.removeFromParent(); }
  tick(dt) {
    const far = dist2(this.p, P.p) > 7000; this.root.node.visible = !far; if (far && !this.on) return;
    this.clock += dt; this.shy -= dt; const t = this.clock;
    if (playing()) {
      if (!this.on) {
        if (this.shy <= 0 && dist2(this.lamp, P.p) < 480 && !P.sneak && !city.isPocket(P.p)) { this.on = true; this.quiet = 0; this.chirp = 1.2; if (!metMoth) { metMoth = true; say('It likes company. The others will hear it.', 3.5); } }
      } else {
        this.quiet = P.sneak ? this.quiet + dt : 0;
        if (this.quiet > 5 || dist2(this.p, P.p) > 1500 || city.isPocket(P.p) || ashBetween(this.p, this.p)) this.scatter();
        else if ((this.chirp -= dt) <= 0) { this.chirp = 2.6; sound.at('scan', this.p, .55, 2600); noise(this.p, 1300); }
      }
    }
    const r = this.on ? 90 : 70, w = t * (this.on ? 2.6 : 1.5), c = this.on ? add(P.p, V(0, 0, P.sneak ? 160 : 215)) : this.lamp, goal = add(c, V(r * Math.cos(w), r * Math.sin(w), 14 * Math.sin(t * 3.7)));
    const d = dist3(this.p, goal), s = Math.min(d, 480 * dt), was = this.p; if (d > .01) this.p = add(this.p, V(goal.x - was.x, goal.y - was.y, goal.z - was.z), s / d);
    if (s > .01) this.yaw = turnTo(this.yaw, yawTo(was, this.p), dt * 8);
    this.root.node.position.copy(toThree(this.p)); this.root.node.rotation.set(0, -this.yaw * D2R, 0);
    const flap = 12 + 38 * Math.sin(t * 34); this.wings[0].turn(0, 0, flap); this.wings[1].turn(0, 0, -flap);
  }
}
/** One of the machines that never stopped building. It comes down on a cable into a street ahead of the player, welds and goes up again. Enemies hardly hear footsteps beside its torch. The numbers match Mason.h. */
class Mason {
  constructor(at) {
    const M = metalMat(.12), J = this.root = new Joint(null); J.wear('mason_body', M); this.arms = [0, 1, 2].map(() => new Joint(J, 0, 0, -70).wear('mason_arm', M));
    const c = new THREE.Mesh(SHAPES.cyl, M); c.scale.set(16, 9000, 16); c.position.y = 4500; J.node.add(c);
    this.sparks = new THREE.LineSegments(new THREE.BufferGeometry().setAttribute('position', new THREE.BufferAttribute(new Float32Array(84), 3)), new THREE.LineBasicMaterial({ color: 0xffffff, fog: false })); this.sparks.frustumCulled = false;
    this.flare = new THREE.Sprite(new THREE.SpriteMaterial({ map: City.glow(), blending: THREE.AdditiveBlending, depthWrite: false, fog: false })); scene.add(J.node, this.sparks, this.flare);
    this.p = V(at.x, at.y, 5200); this.step = 'travel'; this.t = this.hiss = this.clock = 0; this.wait = 6; this.street = null; this.met = false; this.light = Object.assign(V(), { home: true, dimmed: 0 }); this.draw(.25);
  }
  gone() { for (const o of [this.root.node, this.sparks, this.flare]) o.removeFromParent(); this.sparks.geometry.dispose(); }
  /** An open street some way ahead of the player, with room for the arms. */
  choose() {
    const [r, c] = city.cellAt(P.p), pick = (a, b) => a + Math.floor(Math.random() * (b - a + 1));
    const open = (r, c) => { const d = city.get(r, c); return d && !d.wall; };
    for (let i = 0; i < 60; i++) { const q = [r + pick(3, 9), c + pick(-6, 6)], [y, x] = q, at = city.pos(...q); if (open(y, x) && open(y + 1, x) && open(y - 1, x) && open(y, x + 1) && open(y, x - 1) && city.walkable(...q) && !city.isPocket(at)) return at; }
    return null;
  }
  set(s) { this.step = s; this.t = this.hiss = 0; }
  tick(dt) {
    if (!playing()) { this.light.dimmed = 0; this.sparks.visible = this.flare.visible = false; return; }
    this.clock += dt; this.t += dt; const k = clamp(this.t / 5, 0, 1), part = k * k * (3 - 2 * k); let open = .25;
    if (this.step === 'travel') {
      if (!this.street) { if ((this.wait -= dt) <= 0) { this.wait = 2; this.street = this.choose(); } }
      else { const d = dist2(this.p, this.street), s = Math.min(d, 900 * dt); if (d > 0) { this.p.x += (this.street.x - this.p.x) / d * s; this.p.y += (this.street.y - this.p.y) / d * s; } if (d - s < 1) { this.set('drop'); sound.at('rumble', this.street, .8, 5000); } }
    } else if (this.step === 'drop') { this.p.z = mix(5200, 820, part); open = .25 + .75 * part; if (this.t >= 5) this.set('weld'); }
    else if (this.step === 'weld') {
      open = 1; if ((this.hiss -= dt) <= 0) { this.hiss = 1.3; sound.at('steam', this.street, .5, 3200); }
      if (!this.met && dist2(this.street, P.p) < 1400) { this.met = true; say('It is still building. Beside it, they hardly hear you.', 4); }
      if (this.t >= 16) this.set('lift');
    } else { this.p.z = mix(820, 5200, part); open = 1 - .75 * part; if (this.t >= 5) { this.set('travel'); this.street = null; this.wait = 5; } }
    city.loud = this.step === 'weld' ? { p: this.street, r: 1400 } : null; this.draw(open);
  }
  draw(open) {
    const lit = this.step === 'weld', tip = add(this.p, V(0, 0, -560)); this.root.node.position.copy(toThree(this.p)); this.root.node.rotation.y = -this.clock * 4 * D2R;
    this.arms.forEach((a, i) => a.turn(-34 * (1 - open) + (lit ? 5 * Math.sin(this.clock * (1.7 + .4 * i) + i * 2) : 0), 120 * i, 0));
    this.sparks.visible = this.flare.visible = lit; this.light.dimmed = lit ? rand(1.2, 3.4) : 0; if (!lit) return;
    Object.assign(this.light, add(tip, V(0, 0, 40))); this.flare.position.copy(toThree(tip)); this.flare.scale.setScalar(rand(260, 520));
    const a = this.sparks.geometry.attributes.position; for (let i = 0; i < 14; i++) { const w = V(rand(-1, 1), rand(-1, 1), rand(-1.3, .7)), r = rand(20, 190), u = toThree(add(tip, w, r * .6)), v = toThree(add(tip, w, r)); a.setXYZ(i * 2, u.x, u.y, u.z); a.setXYZ(i * 2 + 1, v.x, v.y, v.z); } a.needsUpdate = true;
  }
}
/** Walks along the whole City on four legs with a block of streets on its back. Each footfall hides other sounds for a moment. The numbers match Porter.h. */
class Porter {
  constructor() {
    const M = shaded(new THREE.MeshLambertMaterial({ color: 0x5a6066 })); M.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <fog_vertex>', '#include <fog_vertex>\n#ifdef USE_FOG\nvFogDepth *= .3;\n#endif'); };      // thinner fog, or nobody would see it
    const J = this.root = new Joint(null), out = HALF + 600, W = City.windows ||= new THREE.MeshBasicMaterial({ color: 0xaebccb }); J.wear('porter_body', M); J.wear('porter_glow', W);
    this.legs = [0, 1, 2, 3].map(i => { const hip = new Joint(J, i < 2 ? 3400 : -3400, i % 2 ? out : -out, 0).wear('porter_thigh', M), knee = new Joint(hip, 0, 0, -9000).wear('porter_shin', M); return { hip, knee }; });
    J.node.traverse(o => { if (o.isMesh) o.castShadow = o.receiveShadow = false; });
    for (const x of [-4300, 4300]) for (const y of [-8000, -4000, 4000, 8000]) { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: City.glow(), blending: THREE.AdditiveBlending, depthWrite: false, fog: false, opacity: .55 })); s.scale.setScalar(2600); s.position.set(y, -60, -x); J.node.add(s); }
    this.light = Object.assign(V(), { home: true, dimmed: 0 });      // its lamps sweep the street below as it passes
    J.node.visible = false; scene.add(J.node); this.skin = M; this.p = V(0, 0, 13500); this.on = this.met = false; this.wait = 30; this.gait = 0; this.way = 1;
  }
  gone() { this.root.node.removeFromParent(); this.skin.dispose(); }
  tick(dt) {
    if (!playing() || city.still()) return;
    if (!this.on) {
      if ((this.wait -= dt) > 0) return; this.on = true; this.way = Math.random() < .5 ? 1 : -1; this.p.x = P.p.x - this.way * 26000; this.root.node.visible = true; this.root.node.rotation.y = this.way > 0 ? 0 : Math.PI;
    }
    const was = Math.floor(this.gait); this.gait += dt / 2.2; this.p.x += this.way * 900 * dt; this.p.z = 13500 + 110 * Math.sin(2 * Math.PI * this.gait); this.root.node.position.copy(toThree(this.p)); this.pose();
    if (Math.floor(this.gait) !== was) this.fall();
    Object.assign(this.light, { x: this.p.x, y: P.p.y + 500 * Math.sin(this.gait * .7), z: 1500, dimmed: 3 * clamp(1.6 - Math.abs(this.p.x - P.p.x) / 5000, 0, 1) });
    if ((this.p.x - P.p.x) * this.way > 30000) { this.on = false; this.wait = rand(60, 100); this.root.node.visible = false; this.light.dimmed = 0; }
  }
  /** Puts the feet where they stand in the world, and bends the legs to reach them. */
  pose() {
    const stride = 900 * 2.2; this.legs.forEach(({ hip, knee }, i) => {
      const c = ((this.gait + (i === 0 || i === 3 ? 0 : 1)) * .5) % 1, stands = c < .5, k = stands ? c * 2 : c * 2 - 1, along = stands ? mix(.5, -.5, k) * stride : mix(-.5, .5, k * k * (3 - 2 * k)) * stride, down = this.p.z + 2500 - (stands ? 0 : 1500 * Math.sin(Math.PI * k));
      const lean = Math.atan2(along, down) / D2R, bend = Math.acos(Math.min(Math.hypot(along, down), 17910) / 18000) / D2R, s = i < 2 ? 1 : -1; hip.turn(lean + bend * s, 0, 0); knee.turn(-2 * bend * s, 0, 0);
    });
  }
  fall() {
    const far = Math.abs(this.p.x - P.p.x); sound.at('impact', V(this.p.x, P.p.y, P.p.z + 2500), 1, 24000); city.thud = { x: this.p.x, r: 7000, t: 1.1 }; city.tremor = Math.max(city.tremor, clamp(1.2 - far / 16000, 0, 1)); if (far < 9000) buzz(70, .5);
    if (far < 7000) { city.burst(add(P.p, V(rand(-700, 700), rand(-700, 700), 800)), 2, 20); if (!this.met) { this.met = true; say('Walk when it walks. Its steps hide yours.', 4.5); } }
  }
}
/** The pale shape of whoever left a record. It walks to the next place to rest and waits for the player. The numbers match Echo.h. */
class Echo {
  constructor(from, to) {
    this.way = city.path(from, to) || []; this.p = V(from.x, from.y, 0); this.age = this.glow = 0; this.fading = false; this.yaw = this.way.length ? yawTo(from, this.way[0]) : 0;
    this.fig = new Figure('survivor2', .1); this.skin = new THREE.MeshBasicMaterial({ color: 0x9fb6c9, transparent: true, opacity: 0, blending: THREE.AdditiveBlending, depthWrite: false, fog: false });
    this.fig.root.node.traverse(o => { if (o.isMesh) { o.material = this.skin; o.castShadow = o.receiveShadow = false; } }); scene.add(this.fig.root.node);
  }
  gone() { this.fig.root.node.removeFromParent(); this.skin.dispose(); }
  tick(dt) {
    if (!playing()) return; this.age += dt; const d = dist2(this.p, P.p), waits = d > 1100; let face = yawTo(this.p, P.p);
    if (!this.way.length || this.age > 200) this.fading = true;
    else if (!waits) { const n = this.way[0], L = dist2(this.p, n), k = Math.min(1, 290 * dt / Math.max(L, .01)); face = yawTo(this.p, n); this.p = V(mix(this.p.x, n.x, k), mix(this.p.y, n.y, k)); if (dist2(this.p, n) < 10) this.way.shift(); }
    this.yaw = turnTo(this.yaw, face, 6 * dt); this.fig.place(this.p, this.yaw); this.fig.animate(waits || this.fading ? 0 : 290, 0, 0, 0, false, dt);
    this.glow = clamp(this.glow + (this.fading ? -dt : dt) / 1.2, 0, 1); this.skin.opacity = .1 * this.glow * (.85 + .15 * Math.sin(this.age * 9)) * clamp(1.4 - d / 5000, .3, 1);
    if (this.fading && !this.glow) { this.gone(); echo = null; }
  }
}
let echo = null, metEcho = false;
function startEcho(from) {
  // The next place to rest comes first, then the end of the act. If a sealed door is in the way, it goes back to the nearest one.
  echo?.gone(); echo = null; const cost = r => r.x > from.x + 800 ? r.x - from.x : 1e6 + Math.abs(r.x - from.x), to = [...rests, edgeSpot].filter(r => dist2(r, from) > 800).sort((a, b) => cost(a) - cost(b)).find(r => city.path(from, r)?.length);
  if (!to) return; echo = new Echo(from, to); sound.at('scan', from, .4, 2500);
}
/** A lit tram that crosses the sky on a rail above the streets. It changes nothing. The numbers match Tram.h. */
class Tram {
  constructor(wait) {
    const thin = (m, k) => { m.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <fog_vertex>', `#include <fog_vertex>\n#ifdef USE_FOG\nvFogDepth *= ${k};\n#endif`); }; m.customProgramCacheKey = () => 'tram' + k; return m; };      // lights carry further through fog than walls do
    const J = this.root = new Joint(null); J.wear('tram_body', Tram.skin ||= thin(new THREE.MeshLambertMaterial({ color: 0x3c4146 }), '.7')).wear('tram_glow', Tram.light ||= thin(new THREE.MeshBasicMaterial({ color: 0xd5e2ee }), '.35'));
    J.node.traverse(o => { o.castShadow = o.receiveShadow = false; }); J.node.visible = this.on = false; scene.add(J.node); this.wait = wait; this.p = V(); this.way = 1;
  }
  gone() { this.root.node.removeFromParent(); }
  tick(dt) {
    const N = this.root.node;
    if (!this.on) {
      if ((this.wait -= dt) > 0) return; const near = city.lines.filter(x => x > P.p.x - 2000 && x < P.p.x + 20000); if (!near.length) { this.wait = 5; return; }
      this.on = N.visible = true; this.way = Math.random() < .5 ? 1 : -1; this.p = V(near[Math.random() * near.length | 0], -this.way * 26000, 5720);
    }
    this.p.y += this.way * 2800 * dt; N.position.copy(toThree(this.p)); if (this.p.y * this.way > 26000) { this.on = N.visible = false; this.wait = rand(10, 30); }
  }
}
let trams = [];
/** A bell on a lamp post. Wound, it rings after a while and everything near comes to look. The numbers match Bell.h. */
class Bell {
  constructor(spot) {
    const M = Bell.skin ||= metalMat(.3), post = add(spot, V(150, 150, 0)), J = this.root = new Joint(null); J.wear('bell_mount', M); this.body = new Joint(J, 34, 0, 262).wear('bell_body', M); this.crank = new Joint(J, 18, 0, 118).wear('bell_crank', M);
    this.spot = spot; this.p = post; J.node.position.copy(toThree(post)); J.node.rotation.y = 135 * D2R; scene.add(J.node); this.reset();
  }
  reset() { this.wound = false; this.tolls = this.t = this.swing = this.st = 0; }
  gone() { this.root.node.removeFromParent(); }
  near(p) { return !this.wound && this.t <= 0 && dist2(p, this.p) < 280 && Math.abs(p.z - this.spot.z) < 300; }
  wind() { this.wound = true; this.tolls = 0; this.t = 6; sound.at('switch', this.p, .5, 2000); }
  tick(dt) {
    this.root.node.visible = dist2(this.p, P.p) < 7000; if (!playing()) return;
    if (this.t > 0 && (this.t -= dt) <= 0 && this.wound) { sound.at('bell', add(this.p, V(0, 0, 262)), 1, 9000); this.swing = 26; this.st = 0; this.wound = ++this.tolls < 3; this.t = this.wound ? 2.4 : 20; noise(this.spot, 4200); }
    if (this.swing > .1) { this.st += dt; this.swing *= Math.exp(-.9 * dt); this.body.turn(0, 0, this.swing * Math.sin(this.st * 5.2)); }
    if (this.wound && !this.tolls) this.crank.turn(0, 0, -90 * this.t);
  }
}
/** A listening horn on a lamp post. For a while everything near that moves is marked, even behind walls. The numbers match Horn.h. */
class Horn {
  constructor(spot) { const J = this.root = new Joint(null); J.wear('horn_body', Bell.skin ||= metalMat(.3)); J.wear('horn_throat', Horn.dark ||= metalMat(.025)); this.spot = spot; this.p = add(spot, V(150, 150, 0)); this.t = 0; J.node.position.copy(toThree(this.p)); J.node.rotation.y = 135 * D2R; scene.add(J.node); }
  gone() { this.root.node.removeFromParent(); }
  near(p) { return this.t <= 0 && dist2(p, this.p) < 280 && Math.abs(p.z - this.p.z) < 300; }
  listen() { this.t = 40; listenT = 9 * (has('ear') ? 2 : 1); listenAt = this.p; sound.at('scan', this.p, .35, 1500); say(heard().length ? 'You hear them through the walls.' : 'Nothing moves near here.', 3); }
  tick(dt) { this.root.node.visible = dist2(this.p, P.p) < 7000; if (playing()) this.t = Math.max(0, this.t - dt); }
}
let horns = [], listenT = 0, listenAt = null, heardMarks = null;
/** It hears what moves. Sentries and sleeping Silicon Life make no sound. */
const heard = () => listenT > 0 ? units.filter(u => u.kind !== 'sentry' && !u.asleep && dist2(u.p, listenAt) < 5000) : [];
function drawHeard() {
  if (!heardMarks) {
    const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = c.height = 64; x.beginPath(); x.moveTo(32, 10); x.lineTo(54, 32); x.lineTo(32, 54); x.lineTo(10, 32); x.closePath(); x.strokeStyle = '#05070a'; x.lineWidth = 14; x.stroke(); x.strokeStyle = '#fff'; x.lineWidth = 6; x.stroke(); const map = new THREE.CanvasTexture(c);
    heardMarks = Array.from({ length: 16 }, () => { const s = new THREE.Sprite(new THREE.SpriteMaterial({ map, color: 0xd9ebff, transparent: true, depthTest: false, depthWrite: false, fog: false, sizeAttenuation: false })); s.scale.setScalar(.036); s.renderOrder = 9; scene.add(s); return s; });
  }
  const list = playing() ? heard() : []; heardMarks.forEach((s, i) => { s.visible = i < list.length; if (s.visible) { s.position.copy(toThree(add(list[i].p, V(0, 0, 130)))); s.material.opacity = .85 * clamp(listenT, 0, 1); } });
}
const nearHorn = p => horns.find(h => h.near(p));
let bells = [];
const nearBell = p => bells.find(b => b.near(p));
let mason = null, porter = null;
let moths = [], metMoth = false;
/** About one lamp in five has a moth, from act 3 on. Some of the others have a bell, from act 2 on. */
function hatch() {
  trams.forEach(t => t.gone()); trams = [6, 20].map(w => new Tram(w));
  horns.forEach(h => h.gone()); listenT = 0; horns = !deep && !actNo ? [] : city.find('L').filter(([r, c]) => (r * 7 + c * 3) % 5 && (r * 5 + c * 11) % 6 && (r * 3 + c * 5) % 9 === 0).map(q => new Horn(city.pos(...q)));
  bells.forEach(b => b.gone()); bells = []; if (deep || actNo) for (const [r, c] of city.find('L')) if ((r * 7 + c * 3) % 5 && (r * 5 + c * 11) % 6 === 0) bells.push(new Bell(city.pos(r, c)));
  echo?.gone(); echo = null; porter?.gone(); porter = deep || actNo >= 3 ? new Porter() : null;
  moths.forEach(m => m.gone()); moths = []; metMoth = false; mason?.gone(); mason = deep || actNo ? new Mason(add(city.point('S', V()), V(3000, 0, 0))) : null; if (!deep && actNo < 2) return;
  for (const [r, c] of city.find('L')) if ((r * 7 + c * 3) % 5 === 0) moths.push(new Moth(add(city.pos(r, c), V(0, 0, 430))));
}

// ------------------------------------------------------------ partner
const LOOKS = { Scientist: ['scientist', .5], Guardian: ['guardian', .8, 1.1], Child: ['child', .36, .66], Keeper: ['keeper', .3] };
class Partner {
  constructor(kind) { this.kind = kind; this.fig = new Figure(...LOOKS[kind]); scene.add(this.fig.root.node);
    if (kind === 'Keeper') {   // the one lamp that never goes out
      const g = new THREE.Mesh(part('gear_lantern_glow'), glowMat), s = new THREE.Sprite(new THREE.SpriteMaterial({ map: City.glow(), blending: THREE.AdditiveBlending, depthWrite: false, fog: false, opacity: .7 })); s.scale.setScalar(260); s.position.set(21.6, 66, -3); this.fig.spine.node.add(g, s); this.lamp = Object.assign(V(), { home: true, dimmed: .55 }); city.lamps.push(this.lamp);
    }
    this.put(startSpot, false); }
  put(at, joined) { Object.assign(this, { p: V(at.x, at.y), yaw: 180, joined, dead: false, skill: 0, trail: [], speed: 0 }); }
  get with() { return this.joined && !this.dead; }
  die() { this.dead = true; this.fig.fall(); }
  gone() { this.fig.root.node.removeFromParent(); }
  tick(dt) {
    this.speed = 0;
    if (!this.joined) this.fig.sit(dt); else if (this.dead) this.fig.lie(dt);
    else {
      this.fig.scared = units.some(u => u.state === 'chase' && u.stun <= 0 && dist2(u.p, this.p) < 2600) ? 1 : 0;
      if (playing()) { this.follow(dt); this.help(dt); }
      this.fig.animate(this.speed, P.sneak ? 1 : 0, 0, 0, false, dt);
    }
    this.fig.place(this.p, this.yaw); if (this.lamp) Object.assign(this.lamp, { x: this.p.x, y: this.p.y, z: this.joined ? 175 : 95 });
  }
  /** Walks exactly where the player walked, which is always safe ground. */
  follow(dt) {
    const T = this.trail; if (P.ground && (!T.length || dist2(T[T.length - 1], P.p) > 60)) T.push(V(P.p.x, P.p.y));
    const gap = dist2(this.p, P.p); if (gap < 210 || !T.length) return;
    this.speed = clamp(gap * 1.1, 150, this.kind === 'Child' ? 430 : 620);
    const n = T[0], L = dist2(this.p, n), s = Math.min(L, this.speed * dt); if (L > .1) { this.yaw = turnTo(this.yaw, yawTo(this.p, n), dt * 8); this.p.x += (n.x - this.p.x) / L * s; this.p.y += (n.y - this.p.y) / L * s; }
    if (dist2(this.p, n) < 10) T.shift();
  }
  help(dt) {
    this.skill += dt;
    if (this.kind === 'Scientist') {
      if (!city.lockedNear(this.p, 800)) this.skill = 0;
      else if (this.skill > 3) { this.skill = 0; city.openDoors(this.p, 800); say('Open. Quickly.', 3); }
    } else if (this.kind === 'Keeper' && this.skill > 20) {
      const u = units.find(u => (u.kind === 'safeguard' || u.kind === 'listener') && u.state === 'chase' && dist2(u.p, this.p) < 1800); if (!u) return;
      const spot = city.pos(...city.near(...city.cellAt(add(u.p, fwd(yawTo(P.p, u.p)), 1600)))); city.burst(add(spot, V(0, 0, 60)), 10, 260); sound.at('switch', spot, 1, 4000); u.distract(spot); this.skill = 0; say('Over there. Go.', 2.5);
    } else if (this.kind === 'Guardian' && this.skill > 25) {
      const i = units.findIndex(u => u.kind !== 'hunter' && u.kind !== 'sentry' && u.state === 'chase' && dist2(u.p, this.p) < 1000);
      if (i >= 0) { units[i].destroy(); units.splice(i, 1); this.skill = 0; }
    }
  }
}

// ------------------------------------------------------------ acts
const FOG_BASE = new THREE.Color(FOG), FOG_DENSE = scene.fog.density, DOME = dome.intensity, SKY = sky.intensity;
function light(dark = 1) {
  const look = act().look, fx = FX.level > 0; LAMP = 4300 * look.lamps; dome.intensity = dark * DOME * mix(1, look.haze, .55) * (fx ? 1.7 : 1); sky.intensity = dark * SKY * mix(1, look.haze, .7) * (fx ? 3 : 1);
}
/** Joins stretches of the City into a floor. Deeper floors are longer, and their enemies notice and run faster. */
/** Random numbers. In the descent of the day they are the same for everyone on that day. */
const today = () => Math.floor(Date.now() / 864e5), dice = salt => day ? seeded(Math.imul(day * 1009 + floor * 31 + salt, 2654435761) >>> 0) : Math.random;
function makeFloor() {
  const roll = dice(0), any = a => a[roll() * a.length | 0], mixUp = a => { a = [...a]; for (let i = a.length - 1; i > 0; i--) { const j = roll() * (i + 1) | 0; [a[i], a[j]] = [a[j], a[i]]; } return a; };
  const parts = mixUp(DEEP.Part), n = Math.min(3 + (floor >> 1), 7), map = [...DEEP.Start[0]];
  for (let i = 0; i < n; i++) { map.push(...parts[i]); if (i === 1 && floor % 4 === 0) map.push(...DEEP.Hunt[0]); if (i % 2 === 1 || n < 4) map.push(...any(DEEP.Shelter)); }
  return { name: 'Floor ' + floor, intro: floor > 1 ? 'Further down. It is not smaller here.' : 'Nobody has drawn this floor.', outro: 'There is another floor below.', partner: 'None', partnerLine: '', fromStart: false, dies: false, scan: false,
    people: mixUp(ACTS.flatMap(a => a.people).filter(q => q[1] === 'GENE: ABSENT')), records: [], shots: [], hazard: ['None', 'Wind', 'Dark', 'Tide'][(floor - 1) % 4], look: any(ACTS).look, map: [...map, ...DEEP.End[0]] };
}
function descend(first, daily) { if (first) { day = daily ? today() : 0; floor = 1; lives = 3 + (day ? 0 : extraLives()); over = false; held = {}; } second = false; dareTold = 0; dare = floor > 1 ? dice(2)() * DARES.length | 0 : -1; deep = makeFloor(); startAct(ACTS.length); }
function buildAct(i) {
  if (i < ACTS.length) { deep = null; dare = -1; }
  units.forEach(u => u.gone()); units = []; people.forEach(q => q.fig.root.node.removeFromParent()); people = []; partner?.gone(); partner = null; city?.dispose();
  actNo = clamp(i, 0, ACTS.length - 1); city = new City(act(), scene, sound); city.drops = (deep || actNo > 1) && act().hazard === 'None'; hatch();
  const look = act().look; scene.fog.color.copy(FOG_BASE).multiplyScalar(look.haze); scene.background.copy(scene.fog.color); scene.fog.density = FOG_DENSE * look.thick;
  light(); FX.u.fxWet.value = look.wet; puffs.length = 0; hot = 0; while (ashes.length) clearAsh(0); if (pipe) { pipe.envAt = null; pipe.last.clear(); }
  startSpot = city.point('S', V()); rests = city.find('H').map(c => city.pos(...c)); edgeSpot = city.point('E', startSpot);
  let n = 0; act().map.forEach((row, r) => [...row].forEach((m, c) => {
    if ((m !== 'n' && m !== 'N') || n >= act().people.length) return;
    const p = city.pos(r, c), [greeting, scan] = act().people[n++], fig = new Figure(['survivor', 'survivor2', 'survivor3'][(actNo * 7 + n) % 3], rand(.14, .26), rand(.9, 1.02)), h = rests.reduce((b, q) => dist2(q, p) < dist2(b, p) ? q : b, rests[0]);
    fig.place(p, yawTo(p, h)); scene.add(fig.root.node); people.push({ p, fig, greeting, scan, met: false });
  }));
  if (act().partner !== 'None') partner = new Partner(act().partner);
}
function startAct(i, rest = -1) {
  rest = Math.min(rest, 9); lesson = rest >= 0 ? 6 : 0; learning = null; streak = 0; tale = { act: i + 1, level: L().name, secs: 0, deaths: [], shots: 0, waste: 0, chases: 0, throws: 0, ash: 0, rests: 0, bells: 0, lamps: 0, done: false, whole: rest < 0 }; log.push(tale); if (log.length > 40) log.shift();
  buildAct(i); phase = 'playing'; phaseT = 0; cardT = 5; rest = Math.min(rest, rests.length - 1); atRest = rest; toldIntro = rest >= 0; partnerSaved = act().fromStart || (rest >= 0 && !!partner);
  if (rest >= 0) city.finds?.forEach(f => { if (f.m === 'k' && f.p.x < rests[rest].x) city.throwOne(f); });   // thrown before this save
  open(''); line = ''; toCheckpoint(); fade = 1; if (deep) return; Object.assign(save, { has: true, act: actNo, rest, high: Math.max(save.high, actNo) }); write(); if (rest < 0) playScene('intro');
}
function finishAct() {
  if (phase !== 'playing') return; tale.done = true; keepLog(); if (act().shots.some(s => s.scene === 'end') && !scene3) return playScene('end', closeAct); closeAct();
}
const short = s => Math.floor(Math.round(s) / 60) + ':' + String(Math.round(s) % 60).padStart(2, '0');
let result = '';
/** Marks for a whole run of an act. The order is kept in the save, and matches MarkNames in CityGameMode.cpp. */
const MARKS = ['Unseen', 'No shot wasted', 'Never lost'], listMarks = bits => MARKS.filter((_, i) => bits >> i & 1).join(', ');
/** Every twelve marks give one more life in the endless descent. */
const countMarks = i => MARKS.filter((_, k) => save.marks[i] >> k & 1).length, extraLives = () => Math.floor(ACTS.reduce((n, _, i) => n + countMarks(i), 0) / 12);
function closeAct() {
  if (deep) { save.deepest = Math.max(save.deepest | 0, floor); if (day) { save.dayFloor = save.day === day ? Math.max(save.dayFloor | 0, floor) : floor; save.day = day; } lives = Math.min(lives + 1, 5 + (day ? 0 : extraLives()) + 2 * has('heart')); result = `Floor ${floor} in ${short(tale.secs)}.  Lives ${lives}.`; second = dare >= 0 && DARES[dare][1](); if (dare >= 0) result += second ? '  Dare kept: take two.' : '  Dare lost.'; floor++; phase = 'done'; phaseT = 0; sound.play('rest', .7); sound.speak(deep.outro); line = ''; return write(); }
  result = `Caught or lost ${tale.deaths.length} times.  Shots ${tale.shots}.  Records ${countRecords(actNo)} of ${act().records.length}.`;
  if (tale.whole) { const best = save.best[actNo] || 1e9, faster = tale.secs < best; save.best[actNo] = Math.min(best, tale.secs); const bits = (tale.chases ? 0 : 1) | (tale.waste ? 0 : 2) | (tale.deaths.length ? 0 : 4); save.marks[actNo] |= bits; if (bits) result += `  Marks: ${listMarks(bits)}.`; result = short(tale.secs) + (faster ? ', your best.  ' : '.  ') + result; }
  phase = actNo + 1 < ACTS.length ? 'done' : 'ended'; phaseT = 0; sound.play('rest', .7); say(act().outro, 9); line = '';
  if (phase === 'ended') save.has = false; else Object.assign(save, { act: actNo + 1, rest: -1, high: Math.max(save.high, actNo + 1) });
  write();
}
function toCheckpoint() {
  city.restore(); units.forEach(u => u.gone()); units = []; reinforceT = 0; hunterOut = false; moths.forEach(m => m.scatter()); bells.forEach(b => b.reset()); horns.forEach(h => { h.t = 0; }); listenT = 0;
  for (const [a, b] of ['12', '34', '56', '78']) city.find(a).forEach((x, i) => { const y = city.find(b)[i]; if (y) units.push(new Unit('safeguard', city.pos(...x), city.pos(...y))); });
  for (const c of city.find('w')) units.push(new Unit('sentry', city.pos(...c)));
  for (const c of city.find('e')) units.push(new Unit('listener', city.pos(...c)));
  for (const c of city.find('s')) units.push(new Unit('silicon', city.pos(...c)));
  const at = rests[atRest] || startSpot; partner?.put(partnerSaved ? add(at, V(0, 130)) : city.point('C', startSpot), partnerSaved);
  // Past the reveal the hunter is already out, a long way back. Its entrance is not played again.
  if (atRest >= 0 && city.find('R').some(([r]) => at.x > r * TILE)) { hunterOut = true; const x = city.point('X', startSpot); units.push(new Unit('hunter', x)); if (act().dies && partner) { partner.put(x, true); partner.die(); } }
  revive(at);
}
let lostTo = '';
/** Something the body does by itself. Moving, aiming or sneaking cuts it short. */
function gesture(name, how) { P.fig.play(name, how); P.fig.act.cancel = true; }
function lose(why) {
  if (phase !== 'playing') return; phase = 'lost'; lostTo = why; if (why === 'caught' || why === 'child') streak++; P.fig.stop(); phaseT = 0; keys.fire = false; tale.deaths.push([why, ...city.cellAt(P.p)]); keepLog();
  say({ fell: 'There is no bottom.', child: 'They took the child.', caught: 'Unregistered human removed.', burned: 'The heat takes everything.' }[why], 3); sound.play(why === 'fell' ? 'impact' : why === 'burned' ? 'steam' : 'shriek', .8);
}
function scan() {
  if (!canAct() || P.scan > 0) return; P.scan = 2; sound.play('scan', .4);
  const q = people.map(o => [dist2(o.p, P.p), o]).filter(o => o[0] < 900).sort((a, b) => a[0] - b[0])[0]?.[1];
  if (!q) return say('NO HUMAN IN RANGE', 2);
  say(q.scan, 4); if (act().scan && dist2(q.p, edgeSpot) < 1500) finishAct();
}
function rest() {
  const f = canAct() && city.switchNear(P.p);
  if (f) {
    city.throwOne(f); P.yaw = yawTo(P.p, f.p); P.fig.play('Throw', { from: .4, to: .9, speed: 1.1, upper: true }); sound.at('switch', f.p, 1, 4000); const left = city.switches(false), done = city.switches(true);
    if (city.switchDoors()) { say('Something opens, further on.', 4); sound.play('rumble', .8); } else { line = `${done} of ${done + left}.`; lineT = 3; } noise(P.p, 2600); return;
  }
  if (canAct() && dist2(P.p, nearRest()) >= 350) { const b = nearBell(P.p); if (b) { note('bells'); b.wind(); P.yaw = yawTo(P.p, b.p); P.fig.play('Throw', { from: .4, to: .9, speed: 1.1, upper: true }); say('It rings soon. Be somewhere else.', 3); } else nearHorn(P.p)?.listen(); }
  if (!canAct() || dist2(P.p, nearRest()) >= 350) return;
  note('rests'); if (atRest !== rests.indexOf(nearRest())) streak = 0; atRest = rests.indexOf(nearRest()); partnerSaved = !!partner?.with; refill(); if (!deep) Object.assign(save, { act: actNo, rest: act().fromStart || !partner || partnerSaved ? atRest : -1 }); write();
  blink = 2.5; say('You sleep. The City keeps building.', 4); sound.play('rest', .6);
}
const NEAR = 12000, countRecords = i => ACTS[i].records.filter((_, k) => save.records[i] >> k & 1).length;
/** Charge cells are taken only when there is room for them. Records are read by walking up to them. */
function takeFinds() {
  if (P.charges < L().charges && city.take(P.p, 'g') >= 0) { P.charges++; P.trickle = 0; sound.play('rest', .5); gesture('Look', { from: .02, to: .5, speed: 1.6, quick: .25 }); if (lineT <= 0) { line = 'One more charge.'; lineT = 2.5; } }
  const i = lineT <= 0 ? city.take(P.p, 'i') : -1; if (i >= 0 && i < act().records.length) { gesture('Look', { from: .05, to: .75, quick: .3 }); say(act().records[i], 6); save.records[actNo] |= 1 << i; write(); startEcho({ ...P.p }); }
}
function tickAct(dt) {
  const at = P.p; city.at(at) && mark(at);
  for (const [r] of city.find('T')) if (at.x > r * TILE) city.begin();
  for (const [r] of city.find('R')) if (!hunterOut && at.x > r * TILE) {
    hunterOut = true; units.push(new Unit('hunter', city.point('X', edgeSpot))); if (act().dies && partner?.with) partner.die(); if (deep) { say('It has your scent.', 4); sound.play('shriek', .6); } playScene('reveal'); return;
  }
  if (!toldIntro && cardT <= 0) { toldIntro = true; say(act().intro, 5); }
  tickDare();
  for (const q of people) if (!q.met && lineT <= 0 && dist2(q.p, at) < 520) { q.met = true; say(q.greeting, 5); }
  if (partner && !partner.joined && dist2(partner.p, at) < 300) { partner.joined = true; say(act().partnerLine, 5); }
  // Safeguard and Silicon Life are enemies too. Lure one into the other.
  units = units.filter(s => {
    if (s.kind !== 'silicon' || s.asleep) return true;
    const g = units.find(u => u.kind === 'safeguard' && dist2(u.p, s.p) < 220); if (!g) return true;
    g.look(s.p); s.destroy(); return false;
  });
  const under = city.cellAt(at); if (city.toFire(...under) <= 0 && at.z < 300 && dist2(at, city.pos(...under)) < 180) return lose('burned');
  const edge = dist2(at, edgeSpot);
  if (city.switchNear(at)) prompt = 'switch';
  else if (dist2(at, nearRest()) < 350) prompt = 'rest';
  else if (act().scan && edge < 900) prompt = TOUCH ? 'Scan' : keyName('scan') + '  scan';
  else if (!act().scan && edge < 300) { if (city.switches(false)) prompt = 'Shut. Switches left behind: ' + city.switches(false); else if (partner && !partner.dead && (!partner.joined || dist2(partner.p, at) > 1000)) prompt = 'Not alone.'; else finishAct(); }
  if (!prompt && nearBell(at)) prompt = 'bell'; if (!prompt && nearHorn(at)) prompt = 'horn'; listenT = Math.max(0, listenT - dt);
  if (echo && !metEcho && lineT <= 0) { metEcho = true; say('An echo. It still walks to where it was safe.', 4.5); }
  if (!toldLamp && (actNo > 0 || deep) && tale.secs > 50 && !P.fly) { toldLamp = true; if (!metDark) say('A bolt can put out a lamp. They see less in the dark.', 5); }
  if (!metDrop && city.drop > .5) { metDrop = true; say('The power drops. They see less until it returns.', 4.5); }
  if (!prompt && city.hz.soon && city.hz.n < 3) prompt = { Wind: 'Wind. Get behind a wall, or sneak to hold on', Tide: 'The water is rising. Slow and loud, but sneak and it hides you', Dark: 'The lamps are failing. They will see less and hear more' }[act().hazard];
  takeFinds(); teach(dt);
  if (reinforceT > 0 && (reinforceT -= dt) <= 0 && units.filter(u => dist2(u.p, at) < NEAR).length < 12) {
    const spots = [...'P12345678'].flatMap(m => city.find(m)).map(c => city.pos(...c)).filter(p => dist2(p, at) > 2000 && dist2(p, at) < NEAR).sort(() => Math.random() - .5), spot = spots.find(p => city.path(p, lastBlast));
    if (spot) { const u = new Unit('safeguard', spot, lastBlast); u.look(lastBlast); units.push(u); }
  }
}
// ------------------------------------------------------------ the film
const film = $('film'); let afterFilm = null;
/** Plays the short film, then goes on. If it cannot play, the game goes on at once. */
function playFilm(then) {
  afterFilm = then; open(''); $('touch').hidden = true; phase = 'film'; phaseT = 0; line = ''; lineT = 0; sound.music(''); sound.speak(''); film.hidden = false; film.currentTime = 0; film.volume = save.volume / 10;
  film.play().catch(() => endFilm());
}
function endFilm() { if (phase !== 'film') return; film.pause(); film.hidden = true; fade = 1; phase = 'title'; phaseT = 0; const go = afterFilm; afterFilm = null; go(); }
film.addEventListener('ended', endFilm); film.addEventListener('error', endFilm);
film.addEventListener('pointerdown', () => { if (phaseT > .5) endFilm(); });
// ------------------------------------------------------------ cutscenes
/** Camera moves from CityActs.h. The world holds still, apart from breathing bodies, until it ends or is skipped. */
function playScene(kind, then) {
  const shots = act().shots.filter(s => s.scene === kind); if (!shots.length) return then?.();
  if (kind === 'intro') gesture('Look', { from: 0, to: 1, speed: .8, quick: .4 });      // wakes, and looks around
  scene3 = { shots, i: -1, t: 0, then }; phase = 'scene'; keys.fire = false; document.body.classList.add('scene'); nextShot();
}
function nextShot() {
  const s = scene3; s.t = 0; s.i++; if (s.i >= s.shots.length) return endScene();
  fade = Math.max(fade, .85); say(s.shots[s.i].line, s.shots[s.i].t);
}
function endScene() {
  const { then } = scene3; scene3 = null; document.body.classList.remove('scene'); line = ''; lineT = 0; sound.speak(''); phase = 'playing'; camPos = null; fade = .8; if (then) then(); else phaseT = 0;
}
const anchor = m => m === 'p' ? partner?.p || P.p : m === 'S' ? startSpot : city.point(m, startSpot);
function shotCamera() {
  const s = scene3.shots[scene3.i], k = clamp(scene3.t / s.t, 0, 1), t = k * k * (3 - 2 * k), at = (m, u, v) => { const o = anchor(m); return V(o.x + mix(u[0], v[0], t), o.y + mix(u[1], v[1], t), mix(u[2], v[2], t)); };
  camUE = at(s.a, s.a0, s.a1); cam.position.copy(toThree(camUE)); cam.lookAt(toThree(at(s.b, s.b0, s.b1))); P.fig.root.node.visible = P.gun.visible = true;
}

// ------------------------------------------------------------ playtest log
const LOG = 'blame-playtest-1', log = (() => { try { return JSON.parse(localStorage.getItem(LOG)) || []; } catch { return []; } })();
let tale = { deaths: [], secs: 0, shots: 0, rests: 0 };
const note = k => { tale[k]++; }, keepLog = () => { try { localStorage.setItem(LOG, JSON.stringify(log)); } catch { /* not kept */ } };
const clock = s => Math.floor(s / 60) + 'm ' + String(Math.round(s % 60)).padStart(2, '0') + 's';
const report = () => ['BLAME! playtest', ...log.map(e => `Act ${e.act} ${e.level}: ${e.done ? 'finished' : 'left'} in ${clock(e.secs)}, ${e.deaths.length} deaths, ${e.shots} shots, ${e.rests} rests` + (e.deaths.length ? '. ' + e.deaths.map(d => `${d[0]} at row ${d[1]} col ${d[2]}`).join('; ') : ''))].join('\n');

// ------------------------------------------------------------ first steps, act 1 only
/** Each lesson waits for its place, then stays until the player has done it. */
const LESSONS = [
  { at: 0, show: () => TOUCH ? 'Drag on the left to walk' : `${['up', 'left', 'down', 'right'].map(keyName).join(' ')}  walk`, done: () => dist2(P.p, startSpot) > 260 },
  { at: 3, show: () => TOUCH ? 'Drag on the right to look' : 'Move the mouse to look', done: s => Math.abs(P.look.yaw - s.yaw) > 25 },
  { at: 5, show: () => (TOUCH ? 'Drag further to run' : `Hold ${keyName('run')} to run`) + '. Running is loud', done: () => Math.hypot(P.v.x, P.v.y) > 450 },
  { at: 13, show: () => (TOUCH ? 'Tap Sneak' : `${keyName('sneak')}  sneak`) + '. Hide behind low blocks', done: () => P.sneak },
  { at: 15, show: () => 'Listen. Faster clicking means it is hunting you', done: s => s.t > 6 },
  { at: 16, show: () => TOUCH ? 'Tap Map to see where you have been' : `Hold ${keyName('map')} for your map`, done: () => keys.map },
  { at: 29, show: () => (TOUCH ? 'Tap Throw' : `${keyName('throw')}  throw a bolt`) + '. They go to the sound, not to you', done: () => tale.throws > 0 },
  { at: 33, show: () => (TOUCH ? 'Tap Ash' : `${keyName('ash')}  throw a flask of ash`) + '. Eyes cannot see through it', done: () => tale.ash > 0 },
  { at: 38, show: () => (TOUCH ? 'Hold Fire' : 'Hold the left mouse button') + ' to cut through the sealed wall. Then run', done: () => tale.shots > 0 },
];
let lesson = 0, learning = null;
function teach(dt) {
  if (deep || actNo || lesson >= LESSONS.length || city.isPocket(P.p)) return; const l = LESSONS[lesson];
  if (!learning) { if (P.p.x >= l.at * TILE && cardT <= 0) learning = { t: 0, yaw: P.look.yaw }; return; }
  learning.t += dt; if (!prompt) prompt = l.show();
  if ((learning.t > 1 && l.done(learning)) || learning.t > 25) { lesson++; learning = null; }
}

function mark(p) { const [r, c] = city.cellAt(p); for (let x = -2; x <= 2; x++) for (let y = -2; y <= 2; y++) { const d = city.get(r + x, c + y); if (d) d.seen = true; } }

// ------------------------------------------------------------ menus
const pct = v => v + ' / 10', DETAIL = ['Low', 'Medium', 'High', 'Ultra'];
const step = (k, a, b) => d => { save[k] = clamp(save[k] + d, a, b); applySettings(); write(); };
const PAGES = {
  main: () => [save.has && ['Continue', () => startAct(save.act, save.rest), 'Act ' + (save.act + 1)], ['New game', () => playFilm(() => startAct(0))], ['Watch the film', () => playFilm(toTitle)], ['Acts', () => open('acts')], ['Records', () => open('records')], save.high > 0 && ['Endless descent', () => descend(true), save.deepest ? 'Deepest floor ' + save.deepest : ''], save.high > 0 && ['Descent of the day', () => descend(true, true), save.day === today() ? 'Floor ' + save.dayFloor : 'Same for everyone'], ['Difficulty', null, LEVELS[save.level].name, step('level', 0, 2)], ['Settings', () => open('settings')], ['Controls', () => open('controls')], log.length && ['Playtest report', () => open('report')], ['Credits', () => open('credits')]],
  credits: () => [['Back', back]],
  records: () => [['Back', back]],
  pause: () => [['Resume', pause], phase === 'playing' && !TOUCH && ['Photo mode', startPhoto], !deep && ['Return to checkpoint', () => { pause(); if (scene3) endScene(); toCheckpoint(); fade = 1; }], ['Settings', () => open('settings')], ['Controls', () => open('controls')], ['Title screen', toTitle]],
  settings: () => [['Volume', null, pct(save.volume), step('volume', 0, 10)], ['Voices', null, save.voice ? 'On' : 'Off', () => { save.voice = !save.voice; applySettings(); write(); }], ['Music', null, save.tune ? 'On' : 'Off', () => { save.tune = !save.tune; applySettings(); write(); }], ['Difficulty', null, LEVELS[save.level].name, step('level', 0, 2)], ['Look speed', null, pct(save.look), step('look', 0, 10)], TOUCH && ['Vibration', null, save.buzz ? 'On' : 'Off', () => { save.buzz = !save.buzz; write(); buzz(60); }], ['Invert look', null, save.invert ? 'On' : 'Off', () => { save.invert = !save.invert; write(); }], ['Brightness', null, pct(save.bright), step('bright', 0, 10)], ['Detail', null, DETAIL[save.detail], step('detail', 0, 3)], ['Back', back]],
  acts: () => [...ACTS.slice(0, save.high + 1).map((a, i) => [`${i + 1}  ${a.name}`, () => startAct(i), `Records ${countRecords(i)}/${a.records.length}${save.marks[i] ? `, marks ${countMarks(i)}/3` : ''}${save.best[i] ? ', ' + short(save.best[i]) : ''}`]), ['Back', back]],
  controls: () => TOUCH ? [['Back', back]] : [...ACTIONS.map(([id, name]) => [name, () => { waiting = id; drawMenu(); }, waiting === id ? 'Press a key' : keyName(id)]), ['Reset keys', () => { save.keys = {}; bindKeys(); write(); drawMenu(); }], ['Back', back]],
  photo: () => [],
  finds: () => offered.map(f => [FINDS[f][0], () => takeFind(f), FINDS[f][1]]),
  report: () => [['Copy', copyReport, copied], ['Clear', () => { log.length = 0; keepLog(); back(); }], ['Back', back]],
};
const HELP = [['Left side', 'Drag to move. Drag far to run, which is loud'], ['Right side', 'Drag to look'], ['Sneak', 'Quiet. Hides you behind low blocks'], ['Fire', 'Hold to charge the emitter'], ['Throw', 'Makes a sound where it lands. They go and look'], ['Ash', 'Makes a cloud that eyes cannot see through. Two after each rest'], ['Scan', 'Read the nearest human'], ['Rest', 'Appears in safe rooms. Saves and recharges']];
const creditLines = () => CREDITS.map(l => { const e = document.createElement(l[0] === '#' ? 'h3' : 'p'); e.textContent = l.replace('#', '') || '\u00a0'; return e; });
let copied = '';
async function copyReport() { try { await navigator.clipboard.writeText(report()); copied = 'Copied'; } catch { copied = 'Select the text above'; } drawMenu(); copied = ''; }
let items = [];
function open(p) { if (p === 'main' || p === 'pause') parent = p; page = p; pick = 0; waiting = ''; drawMenu(); sound.hush(p !== '' && phase !== 'title'); }
function back() { open(parent); }
function toTitle() { if (scene3) { scene3.then = null; endScene(); } phase = 'title'; line = ''; lineT = 0; open('main'); title(); }
// Photo mode: the game stands still and the camera flies.
let photo = null;
function startPhoto() { photo = { p: V(camUE.x, camUE.y, camUE.z), yaw: P.look.yaw, pitch: P.look.pitch, shoot: false, told: '' }; fade = 0; open('photo'); clearKeys(); grab(); }
function endPhoto() { photo = null; document.exitPointerLock?.(); clearKeys(); open('pause'); }
function photoCamera(dt) {
  const y = photo.yaw * D2R, q = photo.pitch * D2R, d = V(Math.cos(y) * Math.cos(q), Math.sin(y) * Math.cos(q), Math.sin(q)), k = n => keys[n] ? 1 : 0, s = dt * (keys.run ? 1800 : 600), f = k('up') - k('down'), r = k('right') - k('left');
  const to = add(photo.p, V(d.x * f - Math.sin(y) * r, d.y * f + Math.cos(y) * r, d.z * f + k('jump') - k('sneak')), s), m = add(P.p, V(0, 0, 96)), far = dist3(to, m); to.z = Math.max(15, to.z);
  if ((!city.solid(to) || city.solid(photo.p)) && (far < 3000 || far < dist3(photo.p, m))) photo.p = to;      // it stays near the player and outside the walls
  camUE = photo.p; cam.position.copy(toThree(photo.p)); cam.lookAt(toThree(add(photo.p, d, 1000))); P.fig.root.node.visible = P.gun.visible = true;
}
/** Called straight after a frame is drawn, while the picture is still there. */
function savePhoto() {
  photo.shoot = false; const n = 'blame-' + Date.now() + '.png';
  gl.domElement.toBlob(b => { if (!b) return; const a = document.createElement('a'); a.href = URL.createObjectURL(b); a.download = n; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000); if (photo) photo.told = 'Saved.  '; });
}
function pause() {
  if (page === 'photo') return endPhoto(); if (page === 'finds') return;      // one has to be chosen
  if (page === '' && (phase === 'playing' || phase === 'scene')) { open('pause'); document.exitPointerLock?.(); clearKeys(); } else if (page === 'pause') { open(''); grab(); } else if (page && page !== 'main') back();
}
function drawMenu() {
  const m = $('menu'); m.hidden = page === '' || page === 'photo'; $('touch').hidden = !TOUCH || page !== ''; if (m.hidden) return;
  m.classList.toggle('solid', page !== 'main'); items = PAGES[page]().filter(Boolean); m.replaceChildren();
  const el = (t, text) => { const e = document.createElement(t); if (text) e.textContent = text; return e; };
  if (page === 'main') m.append(el('h1', 'BLAME!'), el('p', 'an adaptation')); else m.append(el('h2', { pause: 'Paused', settings: 'Settings', acts: 'Acts', records: 'Records', controls: 'Controls', report: 'Playtest report', credits: 'Credits', finds: 'Something left on the stairs' }[page]));
  if (page === 'finds') m.append(el('p', second ? 'The dare held. You can carry two things further down.' : 'You can carry one thing further down.')); if (page === 'pause' && listFinds()) m.append(el('p', listFinds())); if (page === 'pause' && dare >= 0) m.append(el('p', dareLine()));
  if (page === 'credits') { const r = el('div'); r.id = 'names'; r.append(...creditLines()); m.append(r); }
  if (page === 'records') { const r = el('div'); r.id = 'names'; ACTS.slice(0, save.high + 1).forEach((a, i) => { r.append(el('h3', a.name)); a.records.forEach((t, k) => r.append(el('p', save.records[i] >> k & 1 ? t : '. . .'))); }); m.append(r); }
  if (page === 'report') { const r = el('pre', report()); r.id = 'reporttext'; m.append(r); }
  if (page === 'controls' && !TOUCH) m.append(el('p', 'Choose an action, then press its new key. The mouse looks, and its left button also fires.'));
  if (page === 'controls' && TOUCH) { const d = el('dl'); HELP.forEach(([k, v]) => d.append(el('dt', k), el('dd', v))); m.append(d); }
  items.forEach(([name, , value], i) => {
    const b = el('button'); b.id = 'item-' + i; b.append(el('b', name)); if (value) b.append(el('span', value)); b.className = i === pick ? 'on' : '';
    b.onpointerenter = () => { pick = i; m.querySelectorAll('button').forEach((o, j) => o.classList.toggle('on', j === i)); }; b.onclick = () => { pick = i; accept(1); }; m.append(b);
  });
  if (pick) $('item-' + pick)?.scrollIntoView({ block: 'nearest' });
}
function accept(d = 1) {
  sound.wake(); const it = items[pick]; if (!it) return;
  if (it[3]) { const k = pick, v = save[{ Volume: 'volume', 'Look speed': 'look', Brightness: 'bright', Detail: 'detail', Difficulty: 'level' }[it[0]]]; it[3](d === 2 ? (v >= ({ Detail: 3, Difficulty: 2 }[it[0]] || 10) ? -99 : 1) : d); pick = k; drawMenu(); }
  else { it[1](); if (page === '') grab(); }
}
// A tap on a setting raises it, and starts again from the lowest after the highest.
$('menu').addEventListener('click', e => { const b = e.target.closest('button'); if (!b || !['settings', 'main'].includes(page)) return; const it = items[+b.id.slice(5)]; if (it?.[3]) { e.stopPropagation(); pick = +b.id.slice(5); accept(2); } }, true);

// ------------------------------------------------------------ controls
const keys = {}, stick = { on: false, x: 0, y: 0, far: false, id: null, ox: 0, oy: 0 };
const clearKeys = () => { for (const k in keys) keys[k] = false; stick.on = false; stick.id = null; $('stick').hidden = true; looks.clear(); };
const ACTIONS = [['up', 'Forward', 'KeyW'], ['down', 'Back', 'KeyS'], ['left', 'Left', 'KeyA'], ['right', 'Right', 'KeyD'], ['run', 'Run (loud)', 'ShiftLeft'], ['sneak', 'Sneak (quiet)', 'KeyC'], ['jump', 'Jump', 'Space'], ['fire', 'Charge the emitter', 'KeyF'], ['scan', 'Scan a human', 'KeyQ'], ['rest', 'Rest and save', 'KeyE'], ['map', 'Map', 'Tab'], ['pause', 'Pause', 'KeyP'], ['throw', 'Throw a bolt', 'KeyG'], ['ash', 'Throw an ash flask', 'KeyH']];
let bound = {}, waiting = '';
function bindKeys() { bound = {}; for (const [id, , key] of ACTIONS) bound[save.keys[id] || key] = id; for (const [k, id] of [['ArrowUp', 'up'], ['ArrowDown', 'down'], ['ArrowLeft', 'left'], ['ArrowRight', 'right'], ['ShiftRight', 'run'], ['Escape', 'pause']]) bound[k] ||= id; }
const keyName = id => { const k = save.keys[id] || ACTIONS.find(a => a[0] === id)[2]; return k.replace(/^(Key|Digit)/, '').replace(/(Left|Right)$/, (s, _, i) => i ? '' : s).replace(/^Arrow/, ''); };
bindKeys();
const jump = () => { if (!canAct()) return; if (P.sneak) P.sneak = false; else if (P.ground) { P.z = 520; P.ground = false; P.p.z = 1; } };
const sneak = () => { if (canAct()) P.sneak = !P.sneak; };
addEventListener('keydown', e => {
  if (['Tab', 'Space', 'ArrowUp', 'ArrowDown'].includes(e.code)) e.preventDefault(); if (e.repeat) return; sound.wake();
  if (waiting) {
    e.preventDefault(); if (e.code !== 'Escape') { const other = bound[e.code], mine = save.keys[waiting] || ACTIONS.find(a => a[0] === waiting)[2]; if (other && other !== waiting) save.keys[other] = mine; save.keys[waiting] = e.code; bindKeys(); write(); }
    const at = pick; waiting = ''; drawMenu(); pick = at; drawMenu(); return;
  }
  if (phase === 'film') { e.preventDefault(); if (phaseT > .5) endFilm(); return; }
  if (phase === 'scene' && !page) { if (e.code === 'Escape' || bound[e.code] === 'pause') pause(); else endSceneSoon(); return; }
  if (page === 'photo') { e.preventDefault(); if (e.code === 'Escape' || bound[e.code] === 'pause') endPhoto(); else if (e.code === 'Enter') photo.shoot = true; else if (bound[e.code]) keys[bound[e.code]] = true; return; }
  if (page) {
    if (page && items.length) {
      const move = { ArrowUp: -1, KeyW: -1, ArrowDown: 1, KeyS: 1 }[e.code]; if (move) { pick = (pick + move + items.length) % items.length; drawMenu(); }
      const adj = { ArrowLeft: -1, KeyA: -1, ArrowRight: 1, KeyD: 1 }[e.code]; if (adj && items[pick][3]) accept(adj);
      if (e.code === 'Enter' || e.code === 'Space') { e.preventDefault(); accept(1); return; }
    }
    if (e.code === 'Escape' || bound[e.code] === 'pause') pause(); return;
  }
  if (phase === 'ended' && phaseT > 14) return endToTitle();
  const id = bound[e.code]; if (!id) return; e.preventDefault(); keys[id] = true;
  ({ jump, sneak, scan, rest, pause, throw: toss, ash: tossAsh })[id]?.();
});
addEventListener('keyup', e => { const id = bound[e.code]; if (id) keys[id] = false; });
// A press during a cutscene skips it, but not in the first moment, when keys are still held from before.
const endSceneSoon = () => { if (scene3 && (scene3.i > 0 || scene3.t > .5)) endScene(); };
addEventListener('blur', () => { if (playing() || (phase === 'scene' && !page)) pause(); clearKeys(); });
document.addEventListener('visibilitychange', () => { if (document.hidden && playing()) pause(); });
let locked = false; const view = $('view');
function grab() { if (!TOUCH) try { view.requestPointerLock()?.catch?.(() => {}); } catch { /* the frame refuses it: dragging still looks around */ } }
document.addEventListener('pointerlockchange', () => { const now = document.pointerLockElement === view; if (locked && !now && (playing() || page === 'photo')) pause(); locked = now; });
function lookBy(dx, dy, k) { const s = k * (.2 + .16 * save.look); if (photo) { photo.yaw += dx * s; photo.pitch = clamp(photo.pitch - dy * s * (save.invert ? -1 : 1), -85, 85); return; } if (!canAct()) return; P.look.yaw += dx * s; P.look.pitch = clamp(P.look.pitch - dy * s * (save.invert ? -1 : 1), -72, 62); }
const looks = new Map();
view.addEventListener('pointerdown', e => {
  sound.wake(); if (phase === 'ended' && phaseT > 14) return endToTitle(); if (photo && locked && e.button === 0) { photo.shoot = true; return; } if (page && !photo) return; if (phase === 'scene') return endSceneSoon();
  if (e.pointerType === 'mouse') { if (locked) { if (e.button === 0) keys.fire = true; } else { grab(); looks.set(e.pointerId, [e.clientX, e.clientY]); } return; }
  looks.set(e.pointerId, [e.clientX, e.clientY]);
});
addEventListener('pointermove', e => {
  if (locked) return lookBy(e.movementX, e.movementY, .11);
  if (e.pointerId === stick.id) {
    let x = (e.clientX - stick.ox) / 62, y = (e.clientY - stick.oy) / 62; const L = Math.hypot(x, y); stick.far = L > 1.12; if (L > 1) { x /= L; y /= L; } stick.x = x; stick.y = y;
    $('stick').classList.toggle('run', stick.far); $('stick').firstElementChild.style.transform = `translate(${x * 46}px,${y * 46}px)`; return;
  }
  const o = looks.get(e.pointerId); if (o) { lookBy(e.clientX - o[0], e.clientY - o[1], e.pointerType === 'mouse' ? .2 : .26); looks.set(e.pointerId, [e.clientX, e.clientY]); }
});
const lift = e => { looks.delete(e.pointerId); if (e.pointerType === 'mouse') keys.fire = false; if (e.pointerId === stick.id) { stick.id = null; stick.on = stick.far = false; stick.x = stick.y = 0; $('stick').hidden = true; } };
addEventListener('pointerup', lift); addEventListener('pointercancel', lift); addEventListener('contextmenu', e => e.preventDefault());
$('touch').addEventListener('pointerdown', e => {
  sound.wake(); if (phase === 'ended' && phaseT > 14) return endToTitle(); if (e.target.closest('button')) return; if (phase === 'scene') return endSceneSoon();
  if (e.clientX < innerWidth * .45 && stick.id === null) {
    Object.assign(stick, { on: true, id: e.pointerId, ox: e.clientX, oy: e.clientY, x: 0, y: 0 }); const s = $('stick'); s.hidden = false; s.style.left = e.clientX + 'px'; s.style.top = e.clientY + 'px'; s.firstElementChild.style.transform = '';
  } else looks.set(e.pointerId, [e.clientX, e.clientY]);
});
const press = (id, down, up) => { const b = $(id); b.addEventListener('pointerdown', e => { e.preventDefault(); sound.wake(); down(); }); if (up) for (const n of ['pointerup', 'pointercancel']) b.addEventListener(n, up); };
press('fire', () => { keys.fire = true; }, () => { keys.fire = false; }); press('jump', jump); press('sneak', sneak); press('scan', scan); press('throw', toss); press('ash', tossAsh); press('rest', rest); press('pause', pause); press('mapb', () => { keys.map = !keys.map; });
// The thumb that holds Fire can also aim.
$('fire').addEventListener('pointerdown', e => { e.target.releasePointerCapture?.(e.pointerId); looks.set(e.pointerId, [e.clientX, e.clientY]); });
addEventListener('pointerup', () => { if (TOUCH && !looks.size) keys.fire = false; });

/** A short shake of the phone or the gamepad. */
function buzz(ms, force = 1) {
  if (!save.buzz) return; if (TOUCH) try { navigator.vibrate?.(ms); } catch { /* not allowed here */ }
  pad.now?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: force, weakMagnitude: force * .6 })?.catch?.(() => {});
}
/** Reads the gamepad once a frame. The buttons match Config/DefaultInput.ini. */
function pad(dt) {
  const g = pad.now = [...(navigator.getGamepads?.() || [])].find(q => q?.connected && q.axes.length > 3); if (!g) return;
  const down = [...g.buttons].map(b => b.pressed || b.value > .4), was = pad.was || [], hit = i => down[i] && !was[i], left = i => !down[i] && was[i], some = down.some((d, i) => d && !was[i]); pad.was = down;
  const dead = v => Math.abs(v) < .18 ? 0 : (v - Math.sign(v) * .18) / .82, [mx, my, lx, ly] = g.axes.map(dead);
  if (stick.id === null && !page) Object.assign(stick, { on: !!(mx || my), x: mx, y: my, far: !!down[4] });
  if (left(7)) keys.fire = false; if (left(8)) keys.map = false; if (some) sound.wake();
  if (phase === 'film') { if (some && phaseT > .5) endFilm(); return; }
  if (page && page !== 'photo') {
    if (waiting) return; const move = hit(12) ? -1 : hit(13) ? 1 : 0, turn = hit(14) ? -1 : hit(15) ? 1 : 0;
    if (move && items.length) { pick = (pick + move + items.length) % items.length; drawMenu(); } else if (turn && items[pick]?.[3]) accept(turn); else if (hit(0)) accept(1); else if (hit(1) || hit(9)) pause(); return;
  }
  if (phase === 'scene') { if (hit(9)) pause(); else if (some) endSceneSoon(); return; }
  if (phase === 'ended') { if (some && phaseT > 14) endToTitle(); return; }
  if (lx || ly) lookBy(lx * Math.abs(lx) * dt * 1400, ly * Math.abs(ly) * dt * 950, .11);
  if (photo) { if (hit(0)) photo.shoot = true; else if (hit(1) || hit(9)) endPhoto(); return; }
  if (hit(7)) keys.fire = true; if (hit(8)) keys.map = true;
  for (const [i, act] of [[0, jump], [1, sneak], [2, rest], [3, scan], [5, toss], [6, tossAsh], [9, pause]]) if (hit(i)) act();
}

function endToTitle() { title(); phase = 'title'; open('main'); }
/** The title screen shows the first bridge, with the wanderer standing on it. */
function title() { if (actNo || deep) buildAct(0); else if (!city) buildAct(0); city.restore(); units.forEach(u => u.gone()); units = []; revive(add(city.pos(9, MID + 3), V(0, 0))); P.yaw = 62; line = ''; fade = 1; }

// ------------------------------------------------------------ drawing
/** Low cover between the camera and a standing player would hide them, so the camera rises to look over it. */
function overCover(d) { if (P.sneak) return false; for (let s = 80; s <= P.arm; s += 70) if (city.at(add(P.p, d, -s))?.cover) return true; return false; }
function tickCamera(dt) {
  const t = performance.now() / 1000; let from, aim;
  if (photo) return photoCamera(dt);
  if (scene3) return shotCamera();
  if (phase === 'title') {
    const s = innerWidth < innerHeight ? 0 : 230; from = add(P.p, V(-330 + 25 * Math.sin(t * .11), -430, 70 + 14 * Math.sin(t * .17))); aim = add(from, V(700, 1000 - s, 300));
    cam.position.copy(toThree(from)); cam.lookAt(toThree(aim)); camUE = from; return;
  }
  const y = P.look.yaw * D2R, q = P.look.pitch * D2R, d = V(Math.cos(y) * Math.cos(q), Math.sin(y) * Math.cos(q), Math.sin(q)), side = V(-Math.sin(y), Math.cos(y));
  const pivot = add(P.p, V(0, 0, P.sneak ? 105 : 158)); camPos = camPos ? V(ease(camPos.x, pivot.x, dt, 14), ease(camPos.y, pivot.y, dt, 14), ease(camPos.z, pivot.z, dt, 9)) : pivot;
  P.arm = ease(P.arm, P.charge ? 230 : 430, dt, 5); P.lift = ease(P.lift || 0, overCover(d) ? 130 : 0, dt, 6); let len = P.arm; const off = V(side.x * 50, side.y * 50, 18 + P.lift);
  let k = 1; for (let i = 1; i <= 5; i++) if (city.solid(add(camPos, off, i / 5 * 1.4))) { k = (i - 1) / 5; break; }
  const base = add(camPos, off, k); for (let s = 15; s <= P.arm + 20; s += 15) if (city.solid(add(base, d, -s))) { len = Math.max(20, s - 30); break; }
  from = add(base, d, -len); const shake = 7 * city.tremor + 22 * Math.max(0, P.beamT);
  camUE = from; cam.position.copy(toThree(add(from, V(rand(-1, 1), rand(-1, 1), rand(-1, 1)), shake * .6))); cam.lookAt(toThree(add(from, d, 1000)));
  P.fig.root.node.visible = P.gun.visible = len > 75;
}
const quat = new THREE.Quaternion(), hand = new THREE.Vector3(), FWD = new THREE.Vector3(0, 0, -1);
/** Does not draw people that the fog hides completely. Enemies hide themselves, in Unit.tick. */
/** Close to the camera, or between it and the player. */
function inView(p) { const d = dist2(p, camUE); if (d < 130) return true; const x = P.p.x - camUE.x, y = P.p.y - camUE.y, L = Math.hypot(x, y) || 1, along = ((p.x - camUE.x) * x + (p.y - camUE.y) * y) / L; return d < 290 && along > 0 && along < L && Math.abs((p.x - camUE.x) * y - (p.y - camUE.y) * x) / L < 65; }
// On Low and Medium, all enemies of a kind share their draw calls: one for each part, however many there are.
const crowd = new Map(), sight = new THREE.Frustum(), reach = new THREE.Sphere();
function drawCrowd() {
  const on = !FX.level, far = 2.4 / scene.fog.density + 600; for (const g of crowd.values()) g.list.length = 0;
  if (on) { cam.updateMatrixWorld(); sight.setFromProjectionMatrix(reachM.multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse)); }
  for (const u of units) {
    if (u.fig) continue; const N = u.node; if (!u.parts) { u.parts = []; N.traverse(o => { if (o.isMesh && o !== u.cone) u.parts.push(o); }); }
    if (u.pooled !== on) { u.pooled = on; u.parts.forEach(o => { o.layers.mask = on ? 0 : 1; }); N.matrixWorldAutoUpdate = !on; }
    if (!on || !N.visible) continue; const ray = u.kind === 'sentry'; reach.center.copy(N.position); reach.radius = ray ? 1900 : 500;
    if (!sight.intersectsSphere(reach) || (!ray && dist2(u.p, camUE) > far)) continue; N.updateMatrixWorld();
    for (const o of u.parts) { const key = o.geometry.id + '|' + o.material.id; let g = crowd.get(key); if (!g) crowd.set(key, g = { list: [] }); g.list.push(o); }
  }
  for (const [key, g] of crowd) {
    const n = g.list.length; if (!on) { g.mesh?.removeFromParent(); g.mesh?.dispose(); crowd.delete(key); continue; }
    if (n > (g.room || 0)) { g.mesh?.removeFromParent(); g.mesh?.dispose(); g.room = n + 24; g.mesh = new THREE.InstancedMesh(g.list[0].geometry, g.list[0].material, g.room); g.mesh.frustumCulled = false; scene.add(g.mesh); }
    if (!g.mesh) continue; g.mesh.visible = n > 0; g.mesh.count = n; g.list.forEach((o, i) => g.mesh.setMatrixAt(i, o.matrixWorld)); g.mesh.instanceMatrix.needsUpdate = true;
  }
}
const reachM = new THREE.Matrix4();
function cullBodies() {
  const far = 2.4 / scene.fog.density + 300, show = (node, p) => { node.visible = dist2(p, camUE) < far; };
  for (const q of people) show(q.fig.root.node, q.p); if (partner) { show(partner.fig.root.node, partner.p); if (phase === 'playing' && !photo && inView(partner.p)) partner.fig.root.node.visible = false; }      // never stands in front of the camera
}
function drawPlayer(dt) {
  const aim = P.charge > 0 || P.beamT > 0 ? 1 : 0, speed = phase === 'title' || scene3 ? 0 : Math.hypot(P.v.x, P.v.y);
  P.fig.place(P.p, P.yaw); if (phase === 'lost' && lostTo !== 'fell') P.fig.lie(dt); else { if (P.fig.act?.cancel && (speed > 60 || aim || P.sneak)) P.fig.act.to = Math.min(P.fig.act.to, P.fig.act.t + .02); P.fig.animate(speed, P.sneak ? 1 : 0, aim, P.look.pitch, !P.ground, dt); } P.fig.root.node.updateMatrixWorld(true);
  const el = P.fig.el[1].node; hand.set(0, -34, 0).applyMatrix4(el.matrixWorld);
  const dir = aim ? toThree(V(Math.cos(P.look.yaw * D2R) * Math.cos(P.look.pitch * D2R), Math.sin(P.look.yaw * D2R) * Math.cos(P.look.pitch * D2R), Math.sin(P.look.pitch * D2R)))
    : new THREE.Vector3(0, -1, 0).transformDirection(el.matrixWorld).lerp(toThree(fwd(P.yaw)), .35).normalize();
  P.gun.position.copy(hand).addScaledVector(dir, 14); P.gun.quaternion.copy(quat.setFromUnitVectors(FWD, dir));
  const heat = clamp(P.charge / chargeTime(), 0, 1); P.bars.forEach((b, i) => { b.visible = i < P.charges; b.material.color.setScalar(.6 + .4 * heat); });
  let light = 900 * heat * heat; flash.position.copy(P.gun.position); beam.visible = P.beamT > 0;
  if (P.beamT > 0) {
    P.beamT -= dt; const f = clamp(P.beamT / .9, 0, 1), a = toThree(P.a), b = toThree(P.b); light = 26000 * f * f; flash.position.lerpVectors(a, b, .25);
    beam.position.lerpVectors(a, b, .5); beam.lookAt(b); beam.scale.set(.3 + f, .3 + f, a.distanceTo(b)); beam.children.forEach(m => { m.material.opacity = m.userData.o * f; });
  }
  flash.intensity = light;
}
function drawLamps() {
  const dim = city.dim; if ((act().hazard === 'Dark' || city.drops) && (dim < 1 || drawLamps.was < 1)) light(mix(.3, 1, dim)); drawLamps.was = dim;
  const near = [...city.lamps.filter(l => l.home || dim > .05 && !l.off), ...(city.fires || []).slice(0, 4), ...(mason?.light.dimmed ? [mason.light] : []), ...(porter?.light.dimmed ? [porter.light] : [])].sort((a, b) => dist2(a, P.p) - dist2(b, P.p));
  pool.forEach((l, i) => { const p = near[i], d = p ? dist2(p, P.p) : 1e9; l.intensity = p ? LAMP * (p.home ? p.dimmed || 1 : dim) * clamp((7500 - d) / 2500, 0, 1) : 0; if (p) l.position.copy(toThree(p)); });
}
function drawMap() {
  const c = $('map'), on = keys.map && playing(); c.hidden = !on; if (!on) return;
  const s = Math.floor(clamp(Math.min((innerHeight - 60) / 56, (innerWidth - 60) / COLS), 4, 16)), shown = Math.min(56, city.rows), from = clamp(Math.round(P.p.x / TILE) - 28, 0, city.rows - shown), W = COLS * s + 48, H = shown * s + 40, k = Math.min(devicePixelRatio, 2);
  if (c.width !== W * k || c.height !== H * k) { c.width = W * k; c.height = H * k; c.style.width = W + 'px'; c.style.height = H + 'px'; }
  const x = c.getContext('2d'); x.setTransform(k, 0, 0, k, 0, 0); x.clearRect(0, 0, W, H); x.fillStyle = '#0b0d0fe0'; x.fillRect(0, 0, W, H); x.strokeStyle = '#ccd3da'; x.lineWidth = 1.1; x.beginPath();
  const line = (a, b, e, f, seed) => { const r = seeded(seed), j = () => (r(), (r() - .5) * 3); for (let i = 0; i < 2; i++) { x.moveTo(a + j(), b + j()); x.lineTo(e + j(), f + j()); } };
  const openAt = (r, q) => { const d = city.get(r, q); return d && d.floor && d.m !== '#'; };
  for (const d of city.cells) {
    if (!d.seen || d.r < from || d.r >= from + shown || !openAt(d.r, d.c)) continue; const X = 24 + d.c * s, Y = H - 20 - (d.r - from + 1) * s, z = d.r * 100 + d.c;
    if (!openAt(d.r + 1, d.c)) line(X, Y, X + s, Y, z); if (!openAt(d.r - 1, d.c)) line(X, Y + s, X + s, Y + s, z + 1); if (!openAt(d.r, d.c - 1)) line(X, Y, X, Y + s, z + 2); if (!openAt(d.r, d.c + 1)) line(X + s, Y, X + s, Y + s, z + 3);
    if (d.m === 'H') line(X + 2, Y + s / 2, X + s - 2, Y + s / 2, z + 4);
  }
  // Bells, listening horns and broken lamps, where the player has been.
  const sign = (p, draw) => { const [r, q] = city.cellAt(p), d = city.get(r, q); if (d?.seen && r >= from && r < from + shown) draw(24 + (q + .5) * s, H - 20 - (r - from + .5) * s, r * 100 + q); };
  const shape = (list, at, dots, shut) => list.forEach(o => sign(at(o), (X, Y, z) => dots.forEach(([a, b], i) => { const n = dots[(i + 1) % dots.length]; if (shut || i < dots.length - 1) line(X + a, Y + b, X + n[0], Y + n[1], z + 5 + i); })));
  shape(bells, b => b.spot, [[-7, 5], [7, 5], [0, -8]], true); shape(horns, b => b.spot, [[8, -8], [-7, 0], [8, 8]], false); shape(city.lamps.filter(l => l.off), l => l, [[-7, 0], [0, -7], [7, 0], [0, 7]], true);
  x.stroke(); const mx = 24 + (P.p.y / TILE + MID + .5) * s, my = H - 20 - (P.p.x / TILE - from + .5) * s; x.strokeStyle = '#fff'; x.lineWidth = 2; x.beginPath(); line(mx - 5, my - 5, mx + 5, my + 5, 7); line(mx - 5, my + 5, mx + 5, my - 5, 8); x.stroke();
}
const put = (id, t) => { const e = $(id); if (e.textContent !== t) e.textContent = t; };
function drawText() {
  $('fade').style.opacity = fade; const end = (phase === 'done' || phase === 'ended') && fade > .9 && page === '', card = phase === 'playing' && page === '' ? clamp(cardT, 0, 1) : end ? 1 : 0;
  const roll = phase === 'ended' && phaseT > 11, C = $('credits');
  if (roll && C.hidden) { C.hidden = false; C.firstElementChild.replaceChildren(...creditLines()); } else if (!roll) C.hidden = true;
  $('card').hidden = !card || roll; $('card').style.opacity = card; if (card) { put('cardn', end ? '' : deep ? 'Endless descent' : 'Act ' + (actNo + 1)); put('cardt', end ? act().outro : act().name); put('cardr', end ? result : ''); }
  put('line', page ? '' : line); put('prompt', photo ? photo.told + 'Move and look as usual. Jump and sneak go up and down. Click or Enter saves a picture. Esc leaves' : page ? '' : phase === 'scene' ? (TOUCH ? 'Tap to skip' : 'Any key skips') : phase === 'film' ? '' : phase === 'ended' && phaseT > 14 ? (phaseT < 52 ? '' : TOUCH ? 'Tap for the title screen' : 'Any key for the title screen') : prompt === 'rest' ? (TOUCH ? '' : keyName('rest') + '  rest and save') : prompt === 'switch' ? (TOUCH ? '' : keyName('rest') + '  throw the switch') : prompt === 'bell' ? (TOUCH ? '' : keyName('rest') + '  wind the bell') : prompt === 'horn' ? (TOUCH ? '' : keyName('rest') + '  listen') : prompt);
  $('prompt').classList.toggle('lit', phase === 'playing' && !!prompt);
  $('rest').hidden = !(playing() && ['rest', 'switch', 'bell', 'horn'].includes(prompt)); put('rest', { switch: 'Switch', bell: 'Wind bell', horn: 'Listen' }[prompt] || 'Rest'); $('dot').hidden = !(P.charge > 0 && playing()); $('sneak').classList.toggle('on', P.sneak); $('fire').classList.toggle('on', P.charge > 0);
}

function tick(dt) {
  if (page && phase !== 'title') return;      // paused
  if (playing()) tickAsh(dt);
  if (phase === 'playing' || phase === 'scene') { moths.forEach(m => m.tick(dt)); bells.forEach(b => b.tick(dt)); horns.forEach(h => h.tick(dt)); trams.forEach(t => t.tick(dt)); mason?.tick(dt); porter?.tick(dt); echo?.tick(dt); }
  phaseT += dt; blink -= dt; prompt = ''; if (lineT > 0 && (lineT -= dt) <= 0) line = '';
  if ((impactT -= dt) <= 0) { impactT = rand(18, 50); sound.play('impact', rand(.12, .35), rand(-.8, .8)); }
  let want = 0;
  if (phase === 'film') { if (phaseT > 8 && film.readyState < 2) endFilm(); return; }
  if (scene3) {
    sound.music(scene3.shots[0].scene === 'end' ? 'ending' : '');
    if ((scene3.t += dt) >= scene3.shots[scene3.i].t) nextShot(); fade = Math.max(0, fade - 1.4 * dt); if (!scene3) return;
    units.forEach(u => u.tick(dt)); partner?.tick(dt); people.forEach(q => q.fig.sit(dt)); return;
  }
  if (phase === 'playing') { tale.secs += dt; cardT -= dt; tickAct(dt); if (phase === 'scene') return; want = blink > .8 || P.out > 0 ? 1 : 0; }
  else if (phase === 'lost') { want = 1; if (phaseT > 2.6 && deep && --lives <= 0) { over = true; deep.outro = 'The City closes over you.'; sound.speak(deep.outro); result = `You reached floor ${floor}.  Your deepest finished floor is ${save.deepest | 0}.`; phase = 'done'; phaseT = 2; } else if (phaseT > 2.6) { toCheckpoint(); if (lostTo !== 'fell') gesture('GetUp', { speed: 1.5, quick: .01 }); if (deep) { line = 'Lives left: ' + lives; lineT = 4; } phase = 'playing'; phaseT = 0; } }
  else if (phase === 'done') { want = phaseT > 2 ? 1 : 0; if (phaseT > 7 && !page) { if (over && deep) toTitle(); else if (deep) offerFinds(); else startAct(actNo + 1); } }
  else if (phase === 'ended') want = phaseT > 4 ? 1 : 0;
  sound.music(phase === 'title' ? 'title' : phase === 'ended' ? 'ending' : phase === 'playing' && units.some(u => u.state === 'chase' && u.stun <= 0 && dist2(u.p, P.p) < 5000) ? 'chase' : phase === 'playing' && city.isPocket(P.p) ? 'shelter' : phase === 'playing' || phase === 'done' ? '' : sound.want);
  fade += clamp(want - fade, -1.1 * dt, 1.1 * dt);
  if (phase !== 'title') tickPlayer(dt);
  city.tick(dt, [P.p, ...units.map(u => u.p)]); units.slice().forEach(u => units.includes(u) && u.tick(dt)); partner?.tick(dt); people.forEach(q => q.fig.sit(dt));
}
let last = 0, slow = 0, frames = 0;
function frame(now) {
  requestAnimationFrame(frame); const real = (now - last) / 1000, dt = clamp(real, .001, .05); last = now;
  pad(dt); tick(dt); if (phase === 'film') return; tickCamera(dt); city.cull(camUE, scene.fog.density); cullBodies(); drawCrowd(); drawPlayer(dt); drawLamps(); drawHeard(); drawMap(); drawText();
  sound.ear.p = midOf(); sound.ear.yaw = P.look.yaw; if (FX.level) drawEffects(dt); else gl.render(scene, cam); if (photo?.shoot) savePhoto();
  // Lower the resolution if this device cannot keep up.
  if (real < .3) { slow += real; if (++frames === 90) { const avg = slow / 90; if (avg > 1 / 32 && scaleNow > .55) { scaleNow -= .15; resize(); } else if (avg > 1 / 26 && save.detail > 0 && page === '') { save.detail--; scaleNow = 1; applySettings(); write(); say('Detail lowered to keep the game smooth. Change it in Settings.', 4); } else if (avg < 1 / 55 && scaleNow < 1) { scaleNow = Math.min(1, scaleNow + .05); resize(); } slow = frames = 0; } }
}
title(); applySettings(); drawMenu(); requestAnimationFrame(t => { last = t; frame(t); });

// For testing from the browser console.
window.blame = { P, /** Draws one frame and says what it cost: draw calls and triangles. */ cost() { gl.info.autoReset = false; gl.info.reset(); if (FX.level) drawEffects(.016); else gl.render(scene, cam); gl.info.autoReset = true; return [FX.level, gl.info.render.calls, gl.info.render.triangles]; }, keys, save, startAct, tick, get camera() { return { at: camUE, pivot: camPos, lift: P.lift, len: P.arm }; }, draw(dt) { tickCamera(dt); city.cull(camUE, scene.fog.density); cullBodies(); drawCrowd(); drawPlayer(dt); }, lose, toss, tossAsh, get moths() { return moths; }, get bells() { return bells; }, get horns() { return horns; }, heard, get trams() { return trams; }, get dare() { return { dare, dareTold, second, line: dareLine() }; }, set dare(d) { dare = d; dareTold = 0; }, takeFind, get offered() { return offered; }, get mason() { return mason; }, get porter() { return porter; }, get echo() { return echo; }, pad, startPhoto, endPhoto, get photo() { return photo; }, descend, get deep() { return { deep, floor, lives, over }; }, fireBeam, scan, rest, open, playScene, report, get scene() { return scene3; }, get s() { return { phase, page, actNo, units, partner, city, line, hunterOut, atRest, fade, startSpot, rests, edgeSpot, people }; } };
}
