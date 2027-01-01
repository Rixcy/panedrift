// Same 24 × 12 grid and numbering as the desktop editor.
const presets = {
  Split: [[0,0,12,12], [12,0,12,12]],
  Stack: [[0,0,15,12], [15,0,9,6], [15,6,9,6]],
  Thirds: [[0,0,8,12], [8,0,8,12], [16,0,8,12]],
  Focus: [[0,0,6,12], [6,0,12,12], [18,0,6,12]],
  Quarters: [[0,0,12,6], [12,0,12,6], [0,6,12,6], [12,6,12,6]],
};
const playground = document.querySelector('#playground');
const windowDemo = playground.querySelector('.picture-window');
const stage = playground.querySelector('.stage');
const zones = playground.querySelector('.zones');
const switcher = playground.querySelector('.layout-switcher');
const status = playground.querySelector('#demo-status');
let layout;
let snapped = -1;
let drag;

function tile(tag, [x, y, width, height]) {
  const element = document.createElement(tag);
  element.style.gridArea = `${y + 1} / ${x + 1} / span ${height} / span ${width}`;
  return element;
}

function position() {
  const zone = zones.children[snapped];
  if (!zone) {
    windowDemo.removeAttribute('style');
    return;
  }
  Object.assign(windowDemo.style, {
    left: `${zone.offsetLeft}px`, top: `${zone.offsetTop}px`,
    width: `${zone.offsetWidth}px`, height: `${zone.offsetHeight}px`,
  });
}

function snap(index) {
  snapped = index;
  position();
  windowDemo.classList.toggle('moved', index >= 0);
  status.textContent = `${layout} layout. ` + (index >= 0 ? `Snapped to zone ${index + 1}.` : 'Window centred.');
}

function choose(name) {
  layout = name;
  zones.replaceChildren();
  presets[name].forEach((rect, i) => {
    const zone = tile('button', rect);
    zone.className = rect[0] === 0 ? 'zone' : rect[0] + rect[2] === 24 ? 'zone right' : 'zone middle';
    zone.setAttribute('aria-label', `Snap to zone ${i + 1}`);
    zone.append(document.createElement('span'));
    zone.firstChild.textContent = i + 1;
    zone.addEventListener('click', () => snap(i));
    zones.append(zone);
  });
  for (const button of switcher.querySelectorAll('[data-layout]')) {
    button.setAttribute('aria-pressed', button.dataset.layout === name);
  }
  snap(Math.min(snapped, presets[name].length - 1));
}

for (const [name, rects] of Object.entries(presets)) {
  const button = document.createElement('button');
  button.setAttribute('aria-label', name);
  button.dataset.layout = name;
  const mini = document.createElement('span');
  mini.className = 'mini';
  for (const rect of rects) mini.append(tile('i', rect));
  button.append(mini);
  button.addEventListener('click', () => choose(name));
  switcher.append(button);
}
const reset = document.createElement('button');
reset.className = 'reset';
reset.setAttribute('aria-label', 'Reset demo');
reset.innerHTML = '<svg viewBox="0 0 24 24" class="line" aria-hidden="true"><path d="M4 10a8 8 0 1 1 .8 6m-.8-12v6h6"/></svg>';
reset.addEventListener('click', () => {
  snapped = -1;
  choose('Stack');
});
switcher.append(reset);
choose('Stack');
new ResizeObserver(position).observe(stage);

playground.addEventListener('keydown', (event) => {
  if (drag || event.altKey || event.metaKey || event.ctrlKey) return;
  if (event.key === '0' || event.key === 'Escape') snap(-1);
  else if (zones.children[Number(event.key) - 1]) snap(Number(event.key) - 1);
});

function targetAt(x, y) {
  const col = x * 24 / stage.clientWidth;
  const row = y * 12 / stage.clientHeight;
  return presets[layout].findIndex(([left, top, width, height]) =>
    col >= left && col < left + width && row >= top && row < top + height);
}

windowDemo.addEventListener('pointerdown', (event) => {
  if (event.button !== 0 || drag) return;
  const bounds = windowDemo.getBoundingClientRect();
  drag = { id: event.pointerId, x: event.clientX - bounds.left, y: event.clientY - bounds.top, moved: false };
  windowDemo.setPointerCapture(event.pointerId);
});

windowDemo.addEventListener('pointermove', (event) => {
  if (event.pointerId !== drag?.id) return;
  const rect = stage.getBoundingClientRect();
  const x = event.clientX - rect.left;
  const y = event.clientY - rect.top;
  const left = x - drag.x;
  const top = y - drag.y;
  if (!drag.moved && Math.hypot(left - windowDemo.offsetLeft, top - windowDemo.offsetTop) < 4) return;
  drag.moved = true;
  windowDemo.classList.add('dragging');
  windowDemo.style.left = `${Math.max(0, Math.min(left, rect.width - windowDemo.offsetWidth))}px`;
  windowDemo.style.top = `${Math.max(0, Math.min(top, rect.height - windowDemo.offsetHeight))}px`;
  const index = targetAt(x, y);
  Array.from(zones.children).forEach((zone, i) => zone.classList.toggle('target', i === index));
});

function finish(event) {
  if (event.pointerId !== drag?.id) return;
  const rect = stage.getBoundingClientRect();
  const target = targetAt(event.clientX - rect.left, event.clientY - rect.top);
  const apply = event.type === 'pointerup' && drag.moved && target >= 0;
  drag = null;
  windowDemo.classList.remove('dragging');
  zones.querySelector('.target')?.classList.remove('target');
  snap(apply ? target : snapped);
}
windowDemo.addEventListener('pointerup', finish);
windowDemo.addEventListener('lostpointercapture', finish);
windowDemo.addEventListener('click', (event) => {
  if (event.detail === 0) snap((snapped + 1) % zones.children.length);
});
