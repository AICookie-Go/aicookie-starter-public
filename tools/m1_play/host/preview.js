const screen = document.querySelector('#screen');
const display = screen.getContext('2d');
const back = document.createElement('canvas');
back.width = 320;
back.height = 240;
const ctx = back.getContext('2d');
ctx.font = '16px monospace';
ctx.textBaseline = 'top';
const bits = {F1:1,F2:2,UP:4,DOWN:8,LEFT:16,RIGHT:32,F3:64,F4:128};
const keys = {ArrowUp:'UP',ArrowDown:'DOWN',ArrowLeft:'LEFT',ArrowRight:'RIGHT',
  KeyA:'F1',KeyB:'F2',KeyX:'F3',KeyY:'F4',F1:'F1',F2:'F2',F3:'F3',F4:'F4'};
const active = new Map();
const dialog = document.querySelector('dialog');
let held = 0, pressed = 0, start = performance.now(), reset = true, audio;

function edge(id,key,down) {
  if (down && dialog.open) return;
  if (down) {
    if (window.AudioContext) {
      audio ??= new AudioContext();
      if (audio.state === 'suspended') audio.resume();
    }
    active.set(id,bits[key]);
    pressed |= bits[key] & ~held;
  } else active.delete(id);
  held = 0;
  for (const bit of active.values()) held |= bit;
  for (const b of document.querySelectorAll('[data-key]'))
    b.classList.toggle('held',Boolean(held & bits[b.dataset.key]));
}
for (const b of document.querySelectorAll('[data-key]')) {
  b.onpointerdown = e => {
    if (e.button !== 0) return;
    e.preventDefault();
    b.setPointerCapture(e.pointerId);
    edge(e.pointerId,b.dataset.key,true);
  };
  b.onpointerup = b.onpointercancel = b.onlostpointercapture = e => edge(e.pointerId,null,false);
  b.onclick = e => {
    if (!e.detail) { edge('click',b.dataset.key,true); edge('click',null,false); }
  };
}
window.onkeydown = window.onkeyup = e => {
  if (!keys[e.code] || e.ctrlKey || e.altKey || e.metaKey) return;
  e.preventDefault();
  if (!e.repeat) edge(e.code,keys[e.code],e.type === 'keydown');
};
window.onblur = () => { active.clear(); pressed = 0; edge(null,null,false); };
document.querySelector('#reset').onclick = () => location.reload();
document.querySelector('#device-push').onclick = () => dialog.showModal();
document.querySelector('#download').onclick = e => { e.currentTarget.href = screen.toDataURL(); };

function color(c) {
  return 'rgb('+[(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31].join(',')+')';
}
function draw(line) {
  const [op,x,y,w,h,...rest] = line.split(' ');
  if (op === 'r') {
    ctx.fillStyle = color(rest[0]);
    ctx.fillRect(+x,+y,+w,+h);
  } else if (op === 'b' || op === 'd') {
    ctx.beginPath();
    if (op === 'd') ctx.arc(+x,+y,+w,0,2*Math.PI);
    else ctx.roundRect(+x,+y,+w,+h,+rest[0]);
    ctx.fillStyle = color(op === 'd' ? h : rest[1]);
    ctx.fill();
  } else if (op === 'l') {
    ctx.beginPath();
    ctx.moveTo(+x,+y);
    ctx.lineTo(+w,+h);
    ctx.lineWidth = +rest[0];
    ctx.lineCap = 'round';
    ctx.strokeStyle = color(rest[1]);
    ctx.stroke();
  } else if (op === 't') {
    let left = +x;
    for (const c of rest.join(' ')) {
      const width = c.codePointAt(0) > 127 ? 16 : 12;
      ctx.fillStyle = color(h);
      ctx.fillRect(left,+y,width,16);
      ctx.fillStyle = color(w);
      ctx.fillText(c,left,+y,width);
      left += width;
    }
  } else if (op === 'k' && audio) {
    const click = audio.createBuffer(1,Math.ceil(audio.sampleRate*0.034),audio.sampleRate);
    const samples = click.getChannelData(0);
    for (let i=0;i<samples.length;i++) {
      const t = i / audio.sampleRate;
      samples[i] = (0.27*Math.sin(12300*t)+0.32*(Math.random()-0.5))*Math.exp(-215*t);
    }
    const source = audio.createBufferSource();
    source.buffer = click;
    source.connect(audio.destination);
    source.start();
  } else if (op === 'p') {
    display.drawImage(back,+x,+y,+w,+h,+x,+y,+w,+h);
  } else if (op === 'a' && audio) {
    const osc = audio.createOscillator(), gain = audio.createGain();
    osc.frequency.value = +x;
    gain.gain.value = 0.08;
    gain.gain.exponentialRampToValueAtTime(0.001,audio.currentTime+0.09);
    osc.connect(gain).connect(audio.destination);
    osc.start();
    osc.stop(audio.currentTime+0.1);
  }
}
const page = crypto.randomUUID();
let instance, painted = false, failures = 0;
async function reconnect() {
  try {
    const r = await fetch('/instance',{cache:'no-store',signal:AbortSignal.timeout(2000)});
    if (r.ok && (await r.text()) !== instance) {
      location.reload();
      return;
    }
  } catch { /* The previous process has stopped. Wait for the next preview. */ }
  setTimeout(reconnect,1500);
}
async function tick() {
  const status = document.querySelector('#status');
  const body = [Math.floor(performance.now()-start)>>>0,held,pressed,+reset].join(' ');
  pressed = 0;
  try {
    if (!instance) instance = await (await fetch('/instance',{signal:AbortSignal.timeout(5000)})).text();
    const r = await fetch('/tick',{method:'POST',headers:{'X-Preview':'1','X-Page':page,'X-Instance':instance},body,
      signal:AbortSignal.timeout(5000)});
    if (r.status === 409) { location.reload(); return; }
    if (!r.ok) throw Error();
    for (const line of (await r.text()).split('\n')) draw(line);
    if (reset) {
      document.querySelector('#waiting').hidden = true;
      status.textContent = '本地源码试玩';
      reset = false;
    }
    if (!painted && !document.hidden) {
      const pixels = new Uint32Array(display.getImageData(0,0,320,240).data.buffer);
      if (pixels.some(pixel => pixel !== pixels[0])) {
        painted = true;
        requestAnimationFrame(() => fetch('/painted',{method:'POST',
          headers:{'X-Preview':'1','X-Page':page,'X-Instance':instance}})
          .then(r => { if (!r.ok) painted = false; })
          .catch(() => { painted = false; }));
      }
    }
    failures = 0;
    requestAnimationFrame(tick);
  } catch {
    if (++failures <= 2) {
      // Reconnect without replaying the previous button press.
      setTimeout(tick, failures*500);
      return;
    }
    document.querySelector('#waiting').hidden = true;
    status.textContent = '试玩中断，请检查终端后重启预览';
    status.classList.add('error');
    reconnect();
  }
}
tick();
