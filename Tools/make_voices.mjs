// Speaks every line in CityActs.h with the open-source eSpeak NG synthesiser and writes SourceArt/Voices/*.wav.
// These are stand-ins. To use an actor, record a line and save it over the .wav with the same name.
// Run:  npm i espeak-ng   then   node Tools/make_voices.mjs [--all]     (needs ffmpeg). Existing files are kept unless --all is given.
import fs from 'node:fs'; import path from 'node:path'; import { execFileSync } from 'node:child_process'; import { fileURLToPath } from 'node:url'; import { createRequire } from 'node:module';
const ROOT = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), OUT = path.join(ROOT, 'SourceArt', 'Voices');
const require = createRequire(path.join(process.cwd(), 'x.js')); const { default: ESpeak } = await import(require.resolve('espeak-ng'));
export const slug = s => s.toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '').slice(0, 40);
const src = fs.readFileSync(path.join(ROOT, 'Source/Blame/CityActs.h'), 'utf8'), lines = new Map();
const say = (text, who) => { if (/[a-z]/i.test(text) && !lines.has(slug(text))) lines.set(slug(text), [text, who]); };
const T = 'TEXT\\("([^"]*)"\\)'; let person = 0;
for (const m of src.matchAll(new RegExp(`\\{ ${T}, ${T} \\}`, 'g'))) { say(m[1], ['old', 'woman', 'man', 'woman'][person++ % 4]); say(m[2], 'device'); }
for (const m of src.matchAll(new RegExp(`EScene::\\w+, ${T}`, 'g'))) say(m[1], m[1].startsWith('Take my notes') ? 'scientist' : 'narrator');
for (const m of src.slice(src.indexOf('FAct All[]')).matchAll(new RegExp(`\\{ ${T}, ${T}, ${T}, Map.*?EPartner::(\\w+).*?${T}, Shots`, 'gs'))) { say(m[2], 'device'); say(m[3], 'narrator'); say(m[5], m[4].toLowerCase()); }
for (const m of src.matchAll(/const Records\d+\[\] =\s*\{([\s\S]*?)\n\t\};/g)) for (const r of m[1].matchAll(new RegExp(T, 'g'))) say(r[1], 'narrator');
// The endless descent says these. They stand in the game code, not in CityActs.h.
for (const m of fs.readFileSync(path.join(ROOT, 'Source/Blame/CityGameMode.cpp'), 'utf8').matchAll(/DeepAct\.(?:Intro|Outro) = (.*);/g)) for (const t of m[1].matchAll(new RegExp(T, 'g'))) say(t[1], 'narrator');
say('It has your scent.', 'narrator');
for (const t of ['Unregistered human removed.', 'NO HUMAN IN RANGE']) say(t, 'device');
say('Something opens, further on.', 'narrator'); say('The heat takes everything.', 'narrator'); say('Over there. Go.', 'keeper');
for (const t of ['There is no bottom.', 'They took the child.', 'You sleep. The City keeps building.']) say(t, 'narrator');
say('Open. Quickly.', 'scientist');
// voice, pitch, words per minute, then a filter that seats the voice in a large empty place
const hall = 'aecho=0.8:0.5:90|210|370:0.28|0.18|0.1', VOICES = {
  device: ['en-us+m3', 28, 140, 'highpass=f=350,lowpass=f=2900,acrusher=bits=9:mix=0.35:mode=log,aecho=0.8:0.4:25|50:0.3|0.2'],
  narrator: ['en-gb+m7', 18, 128, `lowpass=f=4200,bass=g=5,${hall}`], old: ['en-gb+croak', 30, 125, `lowpass=f=4600,${hall}`],
  man: ['en-gb+m1', 38, 138, `lowpass=f=4800,${hall}`], woman: ['en-gb+f2', 52, 140, `lowpass=f=5200,${hall}`],
  keeper: ['en-gb+m4', 24, 118, `lowpass=f=4400,${hall}`], scientist: ['en-gb+f4', 46, 150, `lowpass=f=5400,${hall}`], guardian: ['en-gb+f4', 34, 128, `lowpass=f=3800,flanger=delay=4:depth=3:speed=0.4,${hall}`], child: ['en-gb+f5', 88, 138, `lowpass=f=5600,${hall}`],
};
fs.mkdirSync(OUT, { recursive: true });
for (const [id, [text, who]] of lines) {
  const to = path.join(OUT, id + '.wav'); if (fs.existsSync(to) && !process.argv.includes('--all')) continue;
  const [voice, pitch, speed, filter] = VOICES[who], spoken = /^[A-Z :.]+$/.test(text) ? text.toLowerCase() : text;
  const e = await ESpeak({ arguments: ['-w', 'o.wav', '-v', voice, '-p', String(pitch), '-s', String(speed), '-g', '3', spoken], print() {}, printErr() {} });
  const raw = path.join(OUT, '.raw.wav'); fs.writeFileSync(raw, e.FS.readFile('o.wav'));
  execFileSync('ffmpeg', ['-y', '-v', 'error', '-i', raw, '-af', `${filter},loudnorm=I=-19:TP=-2,apad=pad_dur=0.25`, '-ac', '1', '-ar', '22050', '-c:a', 'pcm_s16le', to]); fs.unlinkSync(raw);
}
console.log(lines.size, 'lines');
