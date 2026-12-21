'use strict';

const browserPlayer = typeof WebAssembly.Suspending === 'function' &&
  typeof WebAssembly.promising === 'function' ? 'player-jspi.js' : 'player.js';

// Bit order matches webKeys in the browser build. Use gmRunner's controller
// routes so remapped actions, menu shortcuts and button prompts stay in sync.
const browserControls = (() => {
  const keys = ['a', 'b', 'x', 'y', 'l', 'r', 'select', 'start',
                'up', 'down', 'left', 'right', 'status', 'menu', 'visible'];
  const flags = Object.fromEntries(keys.map((key, index) => [key, 1 << index]));
  const opening = document.createElement('div');
  opening.id = 'opening';
  opening.setAttribute('role', 'status');
  opening.textContent = 'Opening the dungeon…';
  document.body.append(opening);
  const overlay = document.createElement('div');
  overlay.id = 'gamepad';
  overlay.hidden = true;
  overlay.setAttribute('role', 'group');
  overlay.setAttribute('aria-label', 'Touch controls');
  const fingers = new Map();
  const buttons = [];
  let touch = matchMedia('(pointer: coarse)').matches;
  let ready = false, inMenu = false, controller = false, runnerPad = false;
  let held = 0, tapped = 0;

  function group(name) {
    const node = document.createElement('div');
    node.className = name;
    overlay.append(node);
    return node;
  }
  function button(parent, key, label = '') {
    const node = document.createElement('button');
    node.type = 'button';
    node.tabIndex = -1;
    node.dataset.key = key;
    node.setAttribute('aria-label', label || key.toUpperCase());
    if (label) node.textContent = label;
    parent.append(node);
    buttons.push([node, flags[key]]);
  }
  const dpad = group('directions');
  dpad.setAttribute('aria-label', 'D-pad');
  const face = group('face');
  for (const key of ['a','b','x','y']) button(face, key);
  for (const key of ['l','r']) button(overlay, key);
  const middle = group('middle');
  button(middle, 'select', 'Select');
  button(middle, 'start', 'Start');
  const utilities = group('utilities');
  button(utilities, 'status', 'Status');
  button(utilities, 'menu', 'Menu');
  document.body.append(overlay);

  function update() {
    let next = 0;
    for (const mask of fingers.values()) next |= mask;
    if (next === held) return;
    tapped |= next & ~held;
    held = next;
    for (const [node, mask] of buttons) node.classList.toggle('pressed', !!(held & mask));
    for (const dir of ['up','down','left','right']) dpad.classList.toggle(dir, !!(held & flags[dir]));
  }
  function clear() {
    fingers.clear();
    update();
    tapped = 0;
  }
  function show() {
    const visible = ready && touch && !controller && !runnerPad && !inMenu && !document.hidden;
    if (visible === !overlay.hidden) return;
    if (!visible) clear();
    overlay.hidden = !visible;
    document.body.classList.toggle('touch-play', visible);
  }
  function hasPad() {
    try { return Array.from(navigator.getGamepads?.() || []).some(pad => pad?.connected); }
    catch { return false; } // Gamepad access may be disabled in an embedded browser.
  }
  function refreshPads() {
    controller = hasPad();
    show();
  }
  window.addEventListener('gamepadconnected', () => { controller = true; show(); });
  window.addEventListener('gamepaddisconnected', refreshPads);
  window.addEventListener('focus', refreshPads);
  window.addEventListener('blur', clear);
  document.addEventListener('visibilitychange', refreshPads);
  window.addEventListener('keydown', event => {
    if (event.isComposing || event.key === 'Unidentified') return;
    touch = false;
    show();
  }, true);
  // A tap on the picture restores the controls without firing a hidden action.
  window.addEventListener('pointerdown', event => {
    if (overlay.contains(event.target)) return;
    touch = event.pointerType === 'touch' || event.pointerType === 'pen';
    if (touch) refreshPads();
    else show();
  }, true);

  function direction(x, y) {
    const rect = dpad.getBoundingClientRect();
    const dx = (x - rect.left) / rect.width - 0.5;
    const dy = (y - rect.top) / rect.height - 0.5;
    const distance = Math.hypot(dx, dy);
    if (distance < 0.09) return 0;
    // Eight equal sectors, with a neutral centre. Continue to track a thumb
    // sliding beyond the disc until it lifts.
    const threshold = Math.sin(Math.PI / 8) * distance;
    return (Math.abs(dx) > threshold ? flags[dx < 0 ? 'left' : 'right'] : 0) |
           (Math.abs(dy) > threshold ? flags[dy < 0 ? 'up' : 'down'] : 0);
  }
  function point(event) {
    const {pointerId, clientX: x, clientY: y} = event;
    const control = event.target;
    if (control === dpad) {
      fingers.set(pointerId, direction(x, y));
    } else {
      const target = document.elementFromPoint(x, y)?.closest('[data-key]');
      fingers.set(pointerId, target && overlay.contains(target) ? flags[target.dataset.key] : 0);
    }
    update();
  }
  overlay.addEventListener('pointerdown', event => {
    if (event.button !== 0 || (event.target !== dpad && !event.target.dataset.key)) return;
    event.preventDefault();
    event.target.setPointerCapture(event.pointerId);
    point(event);
  });
  overlay.addEventListener('pointermove', event => {
    if (fingers.has(event.pointerId)) point(event);
  });
  function release(event) {
    if (fingers.delete(event.pointerId)) update();
  }
  for (const type of ['pointerup', 'pointercancel', 'lostpointercapture']) overlay.addEventListener(type, release);
  overlay.addEventListener('contextmenu', event => event.preventDefault());

  return {
    onGameReady() {
      // The title starts on a black frame but already accepts input.
      ready = true;
      opening.textContent = 'Ready';
      opening.classList.add('ready');
      document.body.classList.remove('opening');
      refreshPads();
    },
    readTouch(menu, physicalPad) {
      inMenu = !!menu;
      runnerPad = !!physicalPad;
      show();
      if (overlay.hidden) return 0;
      const state = held | tapped | flags.visible;
      tapped = 0;
      return state;
    },
    stop() {
      ready = false;
      opening.classList.remove('ready');
      document.body.classList.remove('opening');
      show();
    }
  };
})();
