// Web editor for the throttle. Plain JavaScript, nothing loaded from the internet.
//
// The page is drawn from a few variables: `tab` (the list on show), `data` (what
// has been read from the throttle) and `stack` (open editors, the last on top).
// Buttons carry data-a="action"; inputs carry data-b="field" and write straight
// into the open editor's draft without redrawing, so typing is never interrupted.
import { ICONS, ICON_BY_CP } from './icons.js';

const $ = id => document.getElementById(id);
const esc = s => String(s ?? '').replace(/[&<>"']/g, c => `&#${c.charCodeAt(0)};`);
const copy = o => JSON.parse(JSON.stringify(o));
const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;
const byAddr = (a, b) => a.addr - b.addr;
const byName = (a, b) => a.name.localeCompare(b.name);

const cpOf = Object.fromEntries(ICONS.map(i => [i.icon, i.cp]));
const glyph = cp => `<i aria-hidden="true">&#${cp};</i>`;
const icon = name => glyph(cpOf[name]);

const MAX_ADDR = 10239, MAX_FN = 28, MAX_MEMBERS = 8;
const MAIN_FNS = 8;  // buttons on the Loco tab of the 3.5" board (6 on the 2.8")
const BUILTIN = {
  'builtin:0': { name: 'Basic', url: '/fns/builtin-basic.json' },
  'builtin:1': { name: 'Extended', url: '/fns/builtin-extended.json' },
};

// ── Talking to the throttle ─────────────────────────────────────────────────

// One request at a time: the throttle has little memory for several at once.
let queue = Promise.resolve();
function request(method, url, body) {
  const run = async () => {
    const abort = new AbortController();
    const timer = setTimeout(() => abort.abort(), 12000);
    try {
      const response = await fetch(url, {
        method, cache: 'no-store', signal: abort.signal,
        ...(body === undefined ? {} : { headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) }),
      });
      const text = await response.text();
      if (!response.ok) throw Object.assign(new Error(), { status: response.status });
      return text;
    } finally {
      clearTimeout(timer);
    }
  };
  const result = queue.then(run);
  queue = result.catch(() => {});
  return result;
}
const get = async url => JSON.parse(await request('GET', url));
const put = (url, body) => request('PUT', url, body);
async function del(url) {
  try { await request('DELETE', url); } catch (e) { if (e.status !== 404) throw e; }  // already gone is fine
}

function reason(e) {
  if (e instanceof SyntaxError) return 'The throttle sent something this page could not read.';
  switch (e.status) {
    case undefined: return 'The throttle didn’t answer. Check you are on the same WiFi.';
    case 403: return 'Editing is off. On the throttle, open Settings › Throttle Programming.';
    case 507: return 'The throttle couldn’t store it. It may be out of space.';
    case 503: return 'The throttle is busy.';
    default:  return `The throttle reported a problem (${e.status}).`;
  }
}

// ── Data ────────────────────────────────────────────────────────────────────

const data = {};
const loaders = {
  locos: async () => (await get('/locos')).map(l => ({ addr: parseInt(l.file.match(/\d+/)), name: l.name, functions: l.functions })).filter(l => l.addr),
  fns: () => get('/fns'),
  consists: async () => (await get('/consists')).map(c => ({ file: c.file, name: c.name, members: c.members })),
  groups: async () => {
    try { return (await get('/groups.json')).map(g => ({ name: g.name || '', locos: g.locos || [] })); }
    catch (e) { if (e.status === 404) return []; throw e; }
  },
  cs: () => get('/cs'),
};
async function need(...keys) {
  for (const key of keys) data[key] ??= await loaders[key]();
}

const locoFile = addr => `/locos/${addr}.json`;
const locoName = addr => data.locos?.find(l => l.addr === addr)?.name;
const usersOf = file => data.locos.filter(l => l.functions === file);
function setName(f) {
  if (f === 'custom') return 'Own functions';
  return BUILTIN[f]?.name ?? data.fns?.find(s => s.file === f)?.name ?? 'Default functions';
}
function upsert(list, item, match) {
  const at = list.findIndex(match);
  if (at < 0) list.push(item); else list[at] = item;
}

// Functions are edited as { fn, name, latching, off, on, raw }. `raw` keeps
// anything else that was stored with the function, such as colours.
function readFns(rows) {
  return (rows || []).flat().filter(f => f && typeof f === 'object').map(f => {
    const off = f.btn?.idle?.icon || 0, on = f.btn?.pressed?.icon || 0;
    return { fn: f.fn ?? 0, name: f.name || f.btn?.idle?.label || '', latching: f.latching !== false, off, on: on === off ? 0 : on, raw: f };
  });
}
function writeFns(list) {
  return list.map(({ fn, name, latching, off, on, raw }) => {
    const { key, idleDisplay, pressedDisplay, ...rest } = raw || {};
    return [{
      ...rest, fn: +fn, name: name.trim(), latching,
      btn: { idle: { ...rest.btn?.idle, icon: off }, pressed: { ...rest.btn?.pressed, icon: on || off } },
    }];
  });
}
const setCache = {};
async function readSet(ref) {
  const url = BUILTIN[ref]?.url ?? ref;
  return copy(setCache[ref] ??= readFns((await get(url)).functions));
}

// ── Page state ──────────────────────────────────────────────────────────────

let tab = 'locos', search = '', loadError = '', stack = [], restoring = '';
let editing = true, reachable = true, csConnected = false;
const top = () => stack[stack.length - 1];
const isDirty = v => v && JSON.stringify(v.draft) !== v.saved;

const TABS = {
  locos:    { title: 'Locos',     icon: 'train',   needs: ['locos', 'fns'] },
  fns:      { title: 'Functions', icon: 'sliders', needs: ['locos', 'fns'] },
  groups:   { title: 'Groups',    icon: 'star',    needs: ['locos', 'groups'] },
  consists: { title: 'Consists',  icon: 'link',    needs: ['locos', 'consists'] },
  settings: { title: 'Settings',  icon: 'gear',    needs: ['cs'] },
};

// ── Pieces ──────────────────────────────────────────────────────────────────

const header = (title, left = '', right = '') => `<div class="top">${left}<h1>${esc(title)}</h1>${right}</div>`;
const field = (label, key, value, attrs = '') =>
  `<div><label>${label}<input data-b="${key}" value="${esc(value)}" autocomplete="off" ${attrs}></label><div class="err" data-e="${key}"></div></div>`;
const pressed = on => `aria-pressed="${!!on}"`;
const moveButtons = (action, i, count, name) => `<span class="move">
  <button type="button" class="icon" data-a="${action}" data-i="${i}" data-by="-1" ${i ? '' : 'disabled'} aria-label="Move ${esc(name)} up">${icon('up')}</button>
  <button type="button" class="icon" data-a="${action}" data-i="${i}" data-by="1" ${i < count - 1 ? '' : 'disabled'} aria-label="Move ${esc(name)} down">${icon('down')}</button></span>`;
const searchBar = (what, add) => `<div class="two"><input type="search" data-search value="${esc(search)}" placeholder="Search ${what}" aria-label="Search ${what}">
  <button class="primary fix" data-a="add">+ ${add}</button></div>`;
const empty = (name, title, text, buttons) => `<div class="empty">${icon(name)}<h2>${title}</h2><p>${text}</p>${buttons}</div>`;
const itemRow = (a, i, title, sub, current, lead = '') =>
  `<button class="row" data-a="${a}" data-i="${esc(i)}" ${current ? 'aria-current="true"' : ''}>${lead}<span class="grow"><b>${esc(title)}</b>${sub ? `<small>${esc(sub)}</small>` : ''}</span><span class="more"></span></button>`;

// ── Lists ───────────────────────────────────────────────────────────────────

const found = (...text) => text.join(' ').toLowerCase().includes(search.trim().toLowerCase());
const orNone = html => html ? `<div class="box">${html}</div>` : '<p class="hint">Nothing matches your search.</p>';

const lists = {
  locos() {
    if (!data.locos.length) return empty('train', 'No locos yet', 'Add your first loco, or restore a backup.',
      '<button class="primary" data-a="add">+ Add loco</button><button data-a="restore">Restore a backup</button>');
    return searchBar('locos', 'Loco') + orNone(data.locos.sort(byAddr).filter(l => found(l.addr, l.name)).map(l =>
      itemRow('editLoco', l.addr, l.name || 'No name', setName(l.functions), stack[0]?.id === `loco${l.addr}`, `<span class="addr">${l.addr}</span>`)).join(''));
  },
  fns() {
    const sets = data.fns.sort(byName).filter(s => found(s.name));
    return searchBar('sets', 'Set')
      + `<div><h2>Your sets</h2>${data.fns.length ? orNone(sets.map(s => itemRow('editSet', s.file, s.name, usedBy(s.file), stack[0]?.id === s.file)).join(''))
        : '<p class="hint">None yet. Copy a built-in set, or start a new one.</p>'}</div>`
      + `<div><h2>Built in</h2><div class="box">${Object.entries(BUILTIN).map(([ref, s]) =>
        `<div class="row"><span class="grow"><b>${s.name}</b><small>${usedBy(ref)}</small></span><button data-a="copySet" data-i="${ref}" aria-label="Copy ${s.name}">Copy</button></div>`).join('')}</div>
        <p class="hint" style="margin-top:8px">Copy a built-in set to change it.</p></div>`;
  },
  groups() {
    if (!data.groups.length) return empty('star', 'No groups yet', 'Groups make long loco lists quicker to use on the throttle.', '<button class="primary" data-a="add">+ Add group</button>');
    return searchBar('groups', 'Group') + orNone(data.groups.map((g, i) => found(g.name) ? itemRow('editGroup', i, g.name, plural(g.locos.length, 'loco'), stack[0]?.id === `group${i}`) : '').join(''));
  },
  consists() {
    if (!data.consists.length) return empty('link', 'No consists yet', 'A consist runs two or more locos as one.', '<button class="primary" data-a="add">+ Add consist</button>');
    return searchBar('consists', 'Consist') + orNone(data.consists.sort(byName).filter(c => found(c.name, ...c.members)).map(c =>
      itemRow('editConsist', c.file, c.name, c.members.join(' + '), stack[0]?.id === c.file)).join(''));
  },
  settings() {
    const c = data.cs, s = settingsDraft;
    return `<form data-form="settings" novalidate style="flex:none;gap:14px">
      <div><h2>WiFi</h2><div style="display:grid;gap:10px">
        ${field('Network name', 'ssid', s.draft.ssid, 'maxlength="32"')}
        <div><label>Password<input type="password" data-b="password" maxlength="63" autocomplete="new-password" value="${esc(s.draft.password)}" placeholder="${c.has_password ? 'Saved. Type to replace it' : 'None'}"></label></div></div></div>
      <div><h2>Command station</h2><div class="two">${field('Host or IP', 'server', s.draft.server, 'maxlength="32" autocapitalize="off"')}
        <div class="w96">${field('Port', 'port', s.draft.port, 'inputmode="numeric" maxlength="5"')}</div></div>
        <p class="hint" style="margin-top:6px">Using its own WiFi? Enter 192.168.4.1</p></div>
      <button class="primary" ${s.busy ? 'disabled' : ''}>${s.busy ? 'Saving…' : 'Save and reconnect'}</button></form>
      <div><h2>Backup</h2><div class="two"><button data-a="backup" ${restoring ? 'disabled' : ''}>Download</button><button data-a="restore" ${restoring ? 'disabled' : ''}>Restore</button></div>
        <p class="hint" style="margin-top:6px" id="progress">${restoring || 'Locos, function sets, groups and consists. Not your WiFi password.'}</p></div>
      <div><h2>Throttle</h2>${facts([['Free memory', `${c.free_ram} KB`], ['Address', c.ip], ['Version', c.version]])}</div>
      <div><h2>Command station details</h2><div id="station">${stationFacts()}</div></div>`;
  },
};
const facts = rows => `<div class="box">${rows.map(([k, v]) => `<div class="row slim"><span class="grow">${k}</span><span class="fact">${esc(v)}</span></div>`).join('')}</div>`;
function stationFacts() {
  const s = csConnected && data.cs?.station;
  return facts([['Status', csConnected ? 'Connected' : 'Not connected'],
    ...(s ? [['Version', s.version], ['Board', s.board], ['Motor shield', s.shield], ['Build', s.build]].map(([k, v]) => [k, v || 'Unknown']) : [])]);
}
const usedBy = ref => {
  const n = usersOf(ref).length;
  return n ? `Used by ${plural(n, 'loco')}` : 'Not used yet';
};
const settingsDraft = { type: 'settings', draft: null, saved: '', busy: false, tried: false };

// ── Function list editor (used by function sets and by single locos) ────────

function fnList(v) {
  const list = v.draft.functions;
  return `<div><h2>Functions</h2>${list.length ? `<div class="box">${list.map((f, i) =>
    (i === MAIN_FNS ? '<div class="cut">Above: on the Loco tab (first 8, or 6 on the 2.8" screen)<br>Below: on the All functions screen</div>' : '')
    + (v.open === i ? fnOpen(f, i) : `<div class="fnrow"><button type="button" class="open-fn" data-a="openFn" data-i="${i}">
      <span class="fnicon">${f.off ? glyph(f.off) : ''}</span><span class="fnnum">F${esc(f.fn)}</span>
      <span class="grow"><b>${esc(f.name || `F${f.fn}`)}</b><small>${f.latching ? 'On / off' : 'While held'}</small></span></button>
      ${moveButtons('moveFn', i, list.length, f.name || `F${f.fn}`)}</div>`)).join('')}</div>` : '<p class="hint">No functions yet.</p>'}
    <div class="err" data-e="functions"></div></div>
    <button type="button" data-a="addFn">+ Add function</button>`;
}
const iconButton = (f, i, key, none) => `<button type="button" style="width:100%" data-a="pickIcon" data-i="${i}" data-key="${key}" aria-label="Icon when ${key}: ${f[key] ? esc(ICON_BY_CP.get(f[key])?.label ?? 'unknown') : none}">${f[key] ? `${glyph(f[key])} ${esc(ICON_BY_CP.get(f[key])?.label ?? '')}` : none}</button>`;
const fnOpen = (f, i) => `<div class="open">
  <div class="two"><div class="w74">${field('Number', `functions.${i}.fn`, f.fn, 'inputmode="numeric" maxlength="2"')}</div>
    ${field('Name', `functions.${i}.name`, f.name, `maxlength="20" placeholder="F${esc(f.fn)}"`)}</div>
  <div class="seg"><button type="button" data-a="latch" data-i="${i}" data-on="1" ${pressed(f.latching)}>Tap on / off</button>
    <button type="button" data-a="latch" data-i="${i}" ${pressed(!f.latching)}>Only while held</button></div>
  <div class="two"><div><p class="hint" style="margin-bottom:5px">Icon when off</p>${iconButton(f, i, 'off', 'None')}</div><div><p class="hint" style="margin-bottom:5px">Icon when on</p>${iconButton(f, i, 'on', 'Same')}</div></div>
  <div class="two"><button type="button" class="danger" data-a="removeFn" data-i="${i}">Delete</button><button type="button" data-a="openFn" data-i="-1">Done</button></div></div>`;

// ── Editors ─────────────────────────────────────────────────────────────────

const editors = {
  loco: {
    title: v => v.addr ? 'Edit loco' : 'New loco',
    body(v) {
      const d = v.draft, own = d.functions === 'custom', shown = own ? d.own : v.preview;
      const option = (ref, name) => `<option value="${esc(ref)}" ${d.functions === ref ? 'selected' : ''}>${esc(name)}</option>`;
      return `<div class="two"><div class="w112">${field('DCC address', 'addr', d.addr, 'inputmode="numeric" maxlength="5"')}</div>${field('Name', 'name', d.name, 'maxlength="20"')}</div>
        <label>Functions<select data-a="chooseSet">
          ${v.missing ? option(d.functions, 'Default functions') : ''}
          <optgroup label="Only this loco">${option('custom', 'Just for this loco')}</optgroup>
          ${data.fns.length ? `<optgroup label="Your sets">${data.fns.sort(byName).map(s => option(s.file, s.name)).join('')}</optgroup>` : ''}
          <optgroup label="Built in">${Object.entries(BUILTIN).map(([ref, s]) => option(ref, s.name)).join('')}</optgroup></select></label>
        <div><h2><span>${shown?.length > MAIN_FNS ? 'First 8, on the Loco tab' : 'On the Loco tab'}</span>${own ? '<button type="button" class="link" data-a="editOwn">Edit functions</button>'
          : BUILTIN[d.functions] ? '<button type="button" class="link" data-a="customise">Change for this loco</button>'
          : v.missing ? '' : '<button type="button" class="link" data-a="editLocoSet">Edit set</button>'}</h2>
          ${!shown ? `<p class="hint">${v.missing ? 'Choose a set to see its functions.' : 'Loading…'}</p>` : !shown.length ? '<p class="hint">No functions yet.</p>'
            : `<div class="grid">${shown.slice(0, MAIN_FNS).map(f => `<div>${f.off ? glyph(f.off) : `<b>F${esc(f.fn)}</b>`}${esc(f.name || `F${f.fn}`)}</div>`).join('')}</div>`}
          ${shown?.length > MAIN_FNS ? `<p class="hint" style="margin-top:8px">+${shown.length - MAIN_FNS} more on the All functions screen</p>` : ''}
          <div class="err" data-e="functions"></div></div>
        ${v.addr ? `<button type="button" class="danger" style="margin-top:auto" data-a="removeLoco">Delete ${esc(v.name || v.addr)}</button>` : ''}`;
    },
    check({ draft: d, addr, stored }) {
      const a = +d.addr, e = {};
      if (!Number.isInteger(a) || a < 1 || a > MAX_ADDR) e.addr = `Use a number from 1 to ${MAX_ADDR}.`;
      else if (a !== addr && a !== stored && data.locos.some(l => l.addr === a)) e.addr = `${a} is already ${locoName(a) || 'in use'}.`;
      if (!d.name.trim()) e.name = 'Give it a name.';
      if (d.functions === 'custom' && !d.own.length) e.functions = 'Add at least one function, or choose a set.';
      return e;
    },
    async save(v) {
      const d = v.draft, addr = +d.addr, name = d.name.trim(), old = v.addr;
      await put(locoFile(addr), { name, functions: d.functions === 'custom' ? writeFns(d.own) : d.functions });
      upsert(data.locos, { addr, name, functions: d.functions }, l => l.addr === addr);
      v.stored = addr;
      if (old && old !== addr) {  // the new file is safely stored before the old one goes
        await need('groups');
        if (data.groups.some(g => g.locos.includes(old))) {
          const groups = data.groups.map(g => ({ ...g, locos: g.locos.map(a => a === old ? addr : a) }));
          await put('/groups.json', groups);
          data.groups = groups;
        }
        await del(locoFile(old));
        data.locos = data.locos.filter(l => l.addr !== old);
        await need('consists').catch(() => {});
        const using = (data.consists || []).filter(c => c.members.includes(old)).map(c => c.name);
        if (using.length) v.note = `Saved. Still using address ${old}: ${using.join(', ')}`;
      }
    },
  },

  set: {
    title: v => v.file ? 'Edit function set' : 'New function set',
    body: v => field('Set name', 'name', v.draft.name, 'maxlength="40"')
      + (v.file && usersOf(v.file).length > 1 ? `<p class="hint">Used by ${usersOf(v.file).length} locos. Changes apply to all of them.</p>` : '') + fnList(v)
      + (v.file && !v.nested ? '<button type="button" class="danger" style="margin-top:auto" data-a="removeSet">Delete this set</button>' : ''),
    check: ({ draft: d }) => ({ ...(d.name.trim() ? {} : { name: 'Give it a name.' }), ...checkFns(d.functions) }),
    async save(v) {
      const file = v.file || `/fns/${Date.now().toString(36)}.json`, name = v.draft.name.trim();
      await put(file, { name, functions: writeFns(v.draft.functions) });
      upsert(data.fns, { file, name }, s => s.file === file);
      setCache[file] = readFns(writeFns(v.draft.functions));
      const below = stack[stack.length - 2];
      if (below?.type === 'loco' && below.draft.functions === file) below.preview = copy(setCache[file]);
    },
  },

  // A loco's own functions: edits go back into the loco, which saves them.
  own: {
    title: () => 'Loco functions',
    body: v => `<p class="hint">Only for ${esc(v.name || 'this loco')}. These are stored when you save the loco.</p>${fnList(v)}`,
    check: ({ draft: d }) => checkFns(d.functions),
    async save(v) { stack[stack.length - 2].draft.own = v.draft.functions; },
    done: 'Done',
  },

  group: {
    title: v => v.index === undefined ? 'New group' : 'Edit group',
    body(v) {
      const chosen = v.draft.locos;
      // Addresses in the group that have no loco file still need a way out
      const all = [...data.locos, ...chosen.filter(a => !locoName(a) && !data.locos.some(l => l.addr === a)).map(addr => ({ addr, name: 'Not in your locos' }))].sort(byAddr);
      return `${field('Name', 'name', v.draft.name, 'maxlength="20"')}<div><h2><span>Locos in this group</span><span>${chosen.length} chosen</span></h2>
        ${all.length ? `<div class="box">${all.map(l => `<button type="button" class="row" role="checkbox" aria-checked="${chosen.includes(l.addr)}" data-a="toggleLoco" data-i="${l.addr}">
          <span class="tick">${icon('check')}</span><span class="addr">${l.addr}</span><span class="grow"><b>${esc(l.name)}</b></span></button>`).join('')}</div>` : '<p class="hint">Add some locos first.</p>'}</div>
        ${v.index === undefined ? '' : '<button type="button" class="danger" style="margin-top:auto" data-a="removeGroup">Delete this group</button>'}`;
    },
    check: ({ draft: d }) => d.name.trim() ? {} : { name: 'Give it a name.' },
    async save(v) {
      const groups = copy(data.groups), group = { name: v.draft.name.trim(), locos: v.draft.locos };
      if (v.index === undefined) groups.push(group); else groups[v.index] = group;
      await put('/groups.json', groups);
      data.groups = groups;
    },
  },

  consist: {
    title: v => v.file ? 'Edit consist' : 'New consist',
    body(v) {
      const m = v.draft.members;
      return `${field('Name', 'name', v.draft.name, 'maxlength="30"')}
        <div><h2>Locos, lead first</h2>${m.length ? `<div class="box">${m.map((x, i) => `<div class="member">
          <div class="line"><span class="addr">${x.address}</span><span class="grow"><b>${esc(locoName(x.address) || 'Not in your locos')}</b><small>${i ? `Loco ${i + 1}` : 'Lead loco'}</small></span>${moveButtons('moveMember', i, m.length, x.address)}</div>
          <div class="line"><div class="seg dir"><button type="button" data-a="reverse" data-i="${i}" ${pressed(!x.reversed)}>Forward</button><button type="button" class="rev" data-a="reverse" data-i="${i}" data-on="1" ${pressed(x.reversed)}>Reverse</button></div>
          <button type="button" class="danger" data-a="removeMember" data-i="${i}">Remove</button></div></div>`).join('')}</div>` : '<p class="hint">Add at least two locos.</p>'}
          <div class="err" data-e="members"></div></div>
        <button type="button" data-a="pickLoco" ${m.length >= MAX_MEMBERS ? 'disabled' : ''}>${m.length >= MAX_MEMBERS ? `${MAX_MEMBERS} locos is the most` : '+ Add loco'}</button>
        <div class="two" style="align-items:center"><span class="grow"><b>Functions to all locos</b><small>Off: lead loco only</small></span>
          <div class="seg fix"><button type="button" data-a="replicate" ${pressed(!v.draft.replicateFunctions)}>Off</button><button type="button" data-a="replicate" data-on="1" ${pressed(v.draft.replicateFunctions)}>On</button></div></div>
        ${v.file ? '<button type="button" class="danger" style="margin-top:auto" data-a="removeConsist">Delete this consist</button>' : ''}`;
    },
    check({ draft: d, file, stored }) {
      const e = {}, target = d.members.length && `/consists/${d.members[0].address}.json`;
      if (!d.name.trim()) e.name = 'Give it a name.';
      if (d.members.length < 2) e.members = 'A consist needs at least two locos.';
      else if (target !== file && target !== stored && data.consists.some(c => c.file === target)) e.members = `Another consist is already led by ${d.members[0].address}.`;
      return e;
    },
    async save(v) {
      const { members, replicateFunctions } = v.draft, name = v.draft.name.trim(), old = v.file;
      const file = `/consists/${members[0].address}.json`;  // named after the lead loco
      await put(file, { name, replicateFunctions, members });
      upsert(data.consists, { file, name, members: members.map(m => m.address) }, c => c.file === file);
      v.stored = file;
      if (old && old !== file) {
        await del(old);
        data.consists = data.consists.filter(c => c.file !== old);
      }
    },
  },
};
function checkFns(list) {
  const e = {};
  if (!list.length) e.functions = 'Add at least one function.';
  list.forEach((f, i) => {
    if (!/^\d+$/.test(f.fn) || +f.fn > MAX_FN) {
      e[`functions.${i}.fn`] = `0 to ${MAX_FN}`;
      e.functions = `Function numbers go from 0 to ${MAX_FN}. Check ${f.name || 'the one without a name'}.`;
    }
  });
  return e;
}

// ── Drawing ─────────────────────────────────────────────────────────────────

function draw(where, html) {
  const el = $(where), scroll = el.querySelector('.scroll')?.scrollTop;
  const active = el.contains(document.activeElement) ? document.activeElement : null;
  const key = active && ['a', 'i', 'by', 'key', 'on', 'b'].map(k => active.dataset[k] === undefined ? '' : `[data-${k}="${CSS.escape(active.dataset[k])}"]`).join('');
  el.innerHTML = html;
  if (scroll) { const s = el.querySelector('.scroll'); if (s) s.scrollTop = scroll; }
  if (key) el.querySelector(key)?.focus({ preventScroll: true });
}

const connText = () => !reachable ? 'Throttle not answering' : !editing ? 'Editing is off' : csConnected ? 'Command station connected' : 'Command station not connected';
function drawStatus() {
  document.querySelectorAll('.conn').forEach(el => {
    el.classList.toggle('ok', reachable && editing && csConnected);
    if (el.textContent !== connText()) el.textContent = connText();
  });
  const banner = !reachable ? ['Lost the throttle', 'Trying again. Check you are on the same WiFi.']
    : !editing ? ['Editing was turned off on the throttle', 'Your changes are still here. Open Settings › Throttle Programming again to save them.'] : null;
  const html = banner ? `<div class="msg">${icon('link-off')}<div><b>${banner[0]}</b><p>${banner[1]}</p></div></div>` : '';
  if ($('banner').dataset.now !== html) { $('banner').innerHTML = html; $('banner').dataset.now = html; }
}

function render() {
  const t = TABS[tab], ready = t.needs.every(k => data[k]);
  document.body.classList.toggle('editing', stack.length > 0);

  draw('nav', Object.entries(TABS).map(([k, x]) => `<button data-a="tab" data-i="${k}" ${k === tab ? 'aria-current="page"' : ''}>${icon(x.icon)}${x.title}</button>`).join('') + '<div class="conn"></div>');
  draw('list', header(t.title, '', tab === 'settings' ? '' : `<button class="icon gear" data-a="tab" data-i="settings" aria-label="Settings">${icon('gear')}</button>`)
    + '<div class="conn"></div><div class="scroll">'
    + (loadError ? `<div class="msg">${icon('alert')}<div><b>Couldn’t load this</b><p>${loadError}</p></div></div><button data-a="reload">Try again</button>`
      : ready ? lists[tab]() : '<p class="loading">Loading…</p>') + '</div>');
  drawEditor();
  drawStatus();
}

function drawEditor() {
  const v = top();
  if (!v) return draw('editor', '');
  const e = editors[v.type];
  draw('editor', `<form data-form="editor" novalidate>${header(e.title(v), `<button type="button" class="icon back" data-a="back" aria-label="Back">${icon('left')}</button>`)}
    <div class="scroll">${v.error ? `<div class="msg" role="alert">${icon('alert')}<div><b>Not saved</b><p>${v.error} Your changes are still here.</p></div></div>` : ''}${e.body(v)}</div>
    <div class="actions"><button type="button" data-a="back">Cancel</button><button class="primary" ${v.busy ? 'disabled' : ''}>${v.busy ? 'Saving…' : v.error ? 'Try again' : e.done || 'Save'}</button></div></form>`);
  showErrors(v, $('editor'));
}

function showErrors(v, root) {
  const e = v.tried ? (v.type === 'settings' ? checkSettings(v.draft) : editors[v.type].check(v)) : {};
  root.querySelectorAll('[data-e]').forEach(el => {
    const text = e[el.dataset.e] || '';
    if (el.textContent !== text) el.textContent = text;
    root.querySelector(`input[data-b="${el.dataset.e}"]`)?.setAttribute('aria-invalid', !!text);
  });
  return e;
}

let toastTimer;
function toast(text) {
  $('toast').textContent = text;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { $('toast').textContent = ''; }, text.length > 40 ? 7000 : 3500);
}

// ── Sheets (confirmations and pickers) ──────────────────────────────────────

let sheetAction = null;
function sheet(html, action) {
  sheetAction = action;
  $('sheet').innerHTML = html;
  if (!$('sheet').open) $('sheet').showModal();
}
function confirmSheet(title, text, yes, no, action, danger = true) {
  sheet(`<h2>${esc(title)}</h2>${text ? `<p>${esc(text)}</p>` : ''}<div class="two"><button data-a="closeSheet">${no}</button><button class="${danger ? 'danger solid' : 'primary'}" data-a="sheetYes">${yes}</button></div>`, action);
}
const closeSheet = () => { sheetAction = null; if ($('sheet').open) $('sheet').close(); };

// ── Opening and closing editors ─────────────────────────────────────────────

function open(view) {
  view.saved = JSON.stringify(view.draft);
  if (view.nested || !stack.length) {
    stack.push(view);
    history.pushState(null, '');  // so the phone's Back button closes the editor
  } else {
    stack = [view];
  }
  render();
  $('editor').querySelector('.scroll').scrollTop = 0;
}
// Runs `next` straight away, or after asking if there are unsaved changes.
function leaving(next) {
  if (stack.some(isDirty)) confirmSheet('Discard your changes?', '', 'Discard', 'Keep editing', next);
  else next();
}
function closeTop() {
  if (top()) top().closing = true;
  history.back();  // popstate does the rest
}
addEventListener('popstate', () => {
  const v = top();
  if (!v) return;
  if ($('sheet').open && !v.closing) { closeSheet(); history.pushState(null, ''); return; }
  if (!v.closing && isDirty(v)) {
    history.pushState(null, '');
    confirmSheet('Discard your changes?', '', 'Discard', 'Keep editing', closeTop);
    return;
  }
  stack.pop();
  render();
});
addEventListener('beforeunload', e => { if (stack.some(isDirty)) e.preventDefault(); });

async function showTab(name) {
  tab = name;
  search = '';
  if (tab === 'settings') delete data.cs;  // free memory changes
  await load();
}
async function load() {
  loadError = '';
  render();
  const wanted = tab;
  try {
    await need(...TABS[wanted].needs);
    if (wanted === 'settings') {
      const { ssid, server, port } = data.cs;
      Object.assign(settingsDraft, { draft: { ssid, server, port, password: '' }, tried: false });
    }
  } catch (e) {
    if (tab === wanted) loadError = reason(e);
  }
  if (tab === wanted) render();
}

// Saves the open editor, keeping everything on screen if it fails.
async function save() {
  const v = top();
  if (!v || v.busy) return;
  v.tried = true;
  const errors = showErrors(v, $('editor'));
  const bad = Object.keys(errors);
  if (bad.length) {
    const row = bad[0].match(/^functions\.(\d+)/);
    if (row && v.open !== +row[1]) { v.open = +row[1]; drawEditor(); }
    ($('editor').querySelector('[aria-invalid=true]') || $('editor').querySelector('.err:not(:empty)'))?.scrollIntoView({ block: 'center' });
    $('editor').querySelector('[aria-invalid=true]')?.focus();
    return;
  }
  v.busy = true; v.error = '';
  drawEditor();
  try {
    await editors[v.type].save(v);
  } catch (e) {
    v.busy = false; v.error = reason(e);
    render();
    if (top() === v) $('editor').querySelector('.scroll').scrollTop = 0;
    return;
  }
  v.busy = false;
  v.saved = JSON.stringify(v.draft);
  if (top() !== v) return render();
  if (v.type !== 'own') toast(v.note || 'Saved');
  closeTop();
}
// Deletes something, then closes its editor.
async function remove(work) {
  const v = top();
  v.busy = true; v.error = '';
  drawEditor();
  try {
    await work();
    v.saved = JSON.stringify(v.draft);
    toast('Deleted');
    if (top() === v) closeTop(); else render();
  } catch (e) {
    v.busy = false; v.error = reason(e);
    render();
  }
}
// Loads what an editor needs, then opens it.
async function openWith(work) {
  try { const view = await work(); if (view) open(view); }
  catch (e) { toast(reason(e)); }
}

async function showPreview(v) {
  const ref = v.draft.functions;
  v.missing = ref !== 'custom' && !BUILTIN[ref] && !data.fns.some(s => s.file === ref);
  v.preview = null;
  if (ref === 'custom' || v.missing) return;
  try { const fns = await readSet(ref); if (v.draft.functions === ref) v.preview = fns; }
  catch (e) { toast(reason(e)); }
  if (top() === v) drawEditor();
}

// ── Settings, backup and restore ────────────────────────────────────────────

function checkSettings(d) {
  const e = {};
  if (!d.ssid.trim()) e.ssid = 'Enter your WiFi name.';
  if (!d.server.trim()) e.server = 'Enter its name or IP.';
  if (!/^\d+$/.test(d.port) || +d.port < 1 || +d.port > 65535) e.port = '1 to 65535';
  return e;
}
async function saveSettings() {
  const s = settingsDraft, d = s.draft;
  s.tried = true;
  if (s.busy || Object.keys(showErrors(s, $('list'))).length) return;
  s.busy = true; render();
  try {
    await put('/cs', { ssid: d.ssid, password: d.password, server: d.server.trim(), port: +d.port });
    Object.assign(data.cs, { ssid: d.ssid, server: d.server.trim(), port: +d.port, has_password: data.cs.has_password || !!d.password });
    d.password = '';
    csConnected = false; // until watch() sees it back
    toast('Saved. The throttle is reconnecting.');
  } catch (e) {
    toast(`Not saved. ${reason(e)}`);
  }
  s.busy = false;
  if (tab === 'settings') render();
}

function progress(text) {
  restoring = text;
  if (tab === 'settings') render(); else if (text) toast(text);
}
async function backup() {
  try {
    progress('Reading from the throttle…');
    const out = {};
    for (const key of ['locos', 'fns', 'consists']) {
      out[key] = [];
      const files = (await get(`/${key}`)).map(f => f.file);
      for (const path of files) {
        out[key].push({ path, data: await get(path) });
        progress(`Reading ${key === 'fns' ? 'function sets' : key}: ${out[key].length} of ${files.length}`);
      }
    }
    delete data.groups;
    await need('groups');
    out.groups = data.groups;
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([JSON.stringify(out)], { type: 'application/json' }));
    a.download = `dcc-ex-cyd-backup-${new Date().toLocaleDateString('sv')}.json`;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
    toast('Backup downloaded');
  } catch (e) {
    toast(`No backup made. ${reason(e)}`);
  }
  progress('');
}
function chooseBackup() {
  const input = Object.assign(document.createElement('input'), { type: 'file', accept: '.json,application/json' });
  input.onchange = async () => {
    let files, groups;
    try {
      const b = JSON.parse(await input.files[0].text());
      files = ['fns', 'locos', 'consists'].flatMap(k => b[k] || [])
        .filter(f => /^\/(fns|locos|consists)\/[\w-]{1,24}\.json$/.test(f.path) && !f.path.startsWith('/fns/builtin-') && f.data);
      groups = Array.isArray(b.groups) ? b.groups : [];
      if (!files.length && !groups.length) throw new Error();
    } catch { return toast('That isn’t a throttle backup.'); }
    const count = k => files.filter(f => f.path.startsWith(`/${k}/`)).length;
    confirmSheet('Restore this backup?',
      `${plural(count('locos'), 'loco')}, ${plural(count('fns'), 'function set')}, ${plural(count('consists'), 'consist')} and ${plural(groups.length, 'group')}. `
      + `Anything with the same number is replaced${groups.length ? ', and so are all your groups' : ''}. Your other locos stay.`,
      'Restore', 'Cancel', () => restore(files, groups), false);
  };
  input.click();
}
async function restore(files, groups) {
  const jobs = files.map(f => ({ url: f.path, body: f.data }));
  if (groups.length) jobs.push({ url: '/groups.json', body: groups });
  let done = 0, problem = null;
  for (const { url, body } of jobs) {
    try { await put(url, body); done++; progress(`Restoring: ${done} of ${jobs.length}`); }
    catch (e) { problem = e; break; }
  }
  ['locos', 'fns', 'groups', 'consists'].forEach(k => delete data[k]);
  Object.keys(setCache).forEach(k => delete setCache[k]);
  restoring = '';
  if (problem) confirmSheet('Restore stopped early', `${done} of ${jobs.length} items were restored. ${reason(problem)} You can safely restore the same file again.`, 'Try again', 'Close', () => restore(files, groups), false);
  else toast('Backup restored');
  await load();
}

// ── What the buttons do ─────────────────────────────────────────────────────

const swap = (list, i, by) => { [list[i], list[i + by]] = [list[i + by], list[i]]; };
const newFn = list => {
  const used = new Set(list.map(f => +f.fn));
  let fn = 0;
  while (used.has(fn) && fn < MAX_FN) fn++;
  return { fn, name: '', latching: true, off: 0, on: 0 };
};

const actions = {
  tab: ({ i }) => { if (i !== tab || stack.length) leaving(() => { const n = stack.length; stack = []; if (n) history.go(-n); showTab(i); }); },
  back: () => { if (isDirty(top())) confirmSheet('Discard your changes?', '', 'Discard', 'Keep editing', closeTop); else closeTop(); },
  reload: load,
  closeSheet,
  sheetYes: () => { const go = sheetAction; closeSheet(); go?.(); },
  backup,
  restore: chooseBackup,

  add: () => leaving(() => {
    if (tab === 'locos') {
      const v = { type: 'loco', draft: { addr: '', name: '', functions: 'builtin:0', own: [] } };
      open(v); showPreview(v);
    } else if (tab === 'fns') open({ type: 'set', draft: { name: '', functions: [] } });
    else if (tab === 'groups') open({ type: 'group', draft: { name: '', locos: [] } });
    else open({ type: 'consist', draft: { name: '', replicateFunctions: false, members: [] } });
    $('editor').querySelector('input')?.focus();
  }),

  editLoco: ({ i }) => leaving(() => openWith(async () => {
    const addr = +i, l = await get(locoFile(addr)), own = Array.isArray(l.functions);
    const v = { type: 'loco', id: `loco${addr}`, addr, name: l.name,
      draft: { addr: String(addr), name: l.name || '', functions: own ? 'custom' : l.functions || '', own: own ? readFns(l.functions) : [] } };
    setTimeout(() => showPreview(v));
    return v;
  })),
  chooseSet: async (_, el) => {
    const v = top(), before = v.draft.functions;
    if (el.value === 'custom' && !v.draft.own.length) return actions.customise(null, null, before);
    v.draft.functions = el.value;
    await showPreview(v);
    if (top() === v) drawEditor();
  },
  // Starts a loco's own functions from the set it was using
  customise: async () => {
    const v = top();
    if (!v.draft.own.length) v.draft.own = copy(v.preview || []);
    v.draft.functions = 'custom'; v.missing = false;
    drawEditor();
    actions.editOwn();
  },
  editOwn: () => { const v = top(); open({ type: 'own', nested: true, name: v.draft.name, draft: { functions: copy(v.draft.own) } }); },
  editLocoSet: () => openWith(async () => {
    const file = top().draft.functions;
    return { type: 'set', nested: true, file, draft: { name: setName(file), functions: await readSet(file) } };
  }),
  removeLoco: () => openWith(async () => {
    const v = top(), addr = v.addr;
    await need('groups', 'consists');
    const groups = data.groups.filter(g => g.locos.includes(addr)).map(g => g.name);
    const consists = data.consists.filter(c => c.members.includes(addr)).map(c => c.name);
    confirmSheet(`Delete ${v.name || addr}?`,
      [groups.length && `It will also be removed from: ${groups.join(', ')}.`, consists.length && `These consists will still use address ${addr}: ${consists.join(', ')}.`].filter(Boolean).join(' ') || 'You can’t undo this.',
      'Delete', 'Keep', () => remove(async () => {
        await del(locoFile(addr));
        data.locos = data.locos.filter(l => l.addr !== addr);
        if (groups.length) {
          const next = data.groups.map(g => ({ ...g, locos: g.locos.filter(a => a !== addr) }));
          await put('/groups.json', next);
          data.groups = next;
        }
      }));
  }),

  editSet: ({ i }) => leaving(() => openWith(async () => ({ type: 'set', id: i, file: i, draft: { name: setName(i), functions: await readSet(i) } }))),
  copySet: ({ i }) => leaving(() => openWith(async () => ({ type: 'set', draft: { name: `My ${BUILTIN[i].name.toLowerCase()} set`, functions: await readSet(i) } }))),
  removeSet: () => {
    const { file, draft } = top(), n = usersOf(file).length;
    confirmSheet(`Delete ${draft.name || 'this set'}?`, n ? `${plural(n, 'loco')} will go back to the default functions.` : 'No locos use it.', 'Delete', 'Keep', () => remove(async () => {
      await del(file);
      data.fns = data.fns.filter(s => s.file !== file);
      delete setCache[file];
    }));
  },

  openFn: ({ i }) => { top().open = +i; drawEditor(); },
  addFn: () => {
    const v = top(), list = v.draft.functions;
    list.push(newFn(list));
    v.open = list.length - 1;
    drawEditor();
    const name = $('editor').querySelector(`[data-b="functions.${v.open}.name"]`);
    name.scrollIntoView({ block: 'center' });
    name.focus();
  },
  removeFn: ({ i }) => { top().draft.functions.splice(+i, 1); top().open = -1; drawEditor(); },
  moveFn: ({ i, by }) => { swap(top().draft.functions, +i, +by); top().open = -1; drawEditor(); },
  latch: ({ i, on }) => { top().draft.functions[i].latching = !!on; drawEditor(); },
  pickIcon: ({ i, key }) => {
    const f = top().draft.functions[i];
    const grid = q => ICONS.filter(x => `${x.label} ${x.icon}`.toLowerCase().includes(q)).map(x =>
      `<button data-a="setIcon" data-i="${i}" data-key="${key}" data-cp="${x.cp}" ${pressed(f[key] === x.cp)}>${glyph(x.cp)}${esc(x.label)}</button>`).join('') || '<p class="hint" style="grid-column:1/-1">No icons match.</p>';
    sheet(`<h2>${key === 'off' ? 'Icon when off' : 'Icon when on'}<button data-a="setIcon" data-i="${i}" data-key="${key}" data-cp="0">${key === 'off' ? 'No icon' : 'Same as off'}</button></h2>
      <input type="search" placeholder="Search icons" aria-label="Search icons"><div class="scroll"><div class="grid">${grid('')}</div></div><button data-a="closeSheet">Cancel</button>`);
    $('sheet').querySelector('input').oninput = e => { $('sheet').querySelector('.grid').innerHTML = grid(e.target.value.trim().toLowerCase()); };
  },
  setIcon: ({ i, key, cp }) => { top().draft.functions[i][key] = +cp; closeSheet(); drawEditor(); },

  editGroup: ({ i }) => leaving(() => open({ type: 'group', id: `group${i}`, index: +i, draft: copy(data.groups[i]) })),
  toggleLoco: ({ i }) => {
    const list = top().draft.locos, at = list.indexOf(+i);
    if (at < 0) list.push(+i); else list.splice(at, 1);
    drawEditor();
  },
  removeGroup: () => {
    const { index } = top();
    confirmSheet(`Delete ${data.groups[index].name || 'this group'}?`, 'The locos in it are kept.', 'Delete', 'Keep', () => remove(async () => {
      const next = data.groups.filter((_, i) => i !== index);
      await put('/groups.json', next);
      data.groups = next;
    }));
  },

  editConsist: ({ i }) => leaving(() => openWith(async () => {
    const c = await get(i);
    return { type: 'consist', id: i, file: i, draft: { name: c.name || '', replicateFunctions: !!c.replicateFunctions, members: (c.members || []).map(m => ({ address: m.address, reversed: !!m.reversed })) } };
  })),
  moveMember: ({ i, by }) => { swap(top().draft.members, +i, +by); drawEditor(); },
  reverse: ({ i, on }) => { top().draft.members[i].reversed = !!on; drawEditor(); },
  removeMember: ({ i }) => { top().draft.members.splice(+i, 1); drawEditor(); },
  replicate: ({ on }) => { top().draft.replicateFunctions = !!on; drawEditor(); },
  pickLoco: () => {
    const used = top().draft.members.map(m => m.address);
    const rows = q => {
      const list = data.locos.filter(l => !used.includes(l.addr) && `${l.addr} ${l.name}`.toLowerCase().includes(q)).sort(byAddr);
      const typed = /^\d+$/.test(q) ? +q : 0;
      const other = typed >= 1 && typed <= MAX_ADDR && !used.includes(typed) && !locoName(typed);
      return (list.length || other ? `<div class="box">${list.map(l => `<button class="row" data-a="addMember" data-i="${l.addr}"><span class="addr">${l.addr}</span><span class="grow"><b>${esc(l.name)}</b></span></button>`).join('')}
        ${other ? `<button class="row" data-a="addMember" data-i="${typed}"><span class="addr">${typed}</span><span class="grow"><b>Use address ${typed}</b><small>Not in your locos</small></span></button>` : ''}</div>` : '<p class="hint">Type a name, or any DCC address.</p>');
    };
    sheet(`<h2>Add loco</h2><input type="search" placeholder="Search, or type an address" aria-label="Search locos or type an address"><div class="scroll">${rows('')}</div><button data-a="closeSheet">Cancel</button>`);
    $('sheet').querySelector('input').oninput = e => { $('sheet').querySelector('.scroll').innerHTML = rows(e.target.value.trim().toLowerCase()); };
  },
  addMember: ({ i }) => { top().draft.members.push({ address: +i, reversed: false }); closeSheet(); drawEditor(); },
  removeConsist: () => {
    const { file, draft } = top();
    confirmSheet(`Delete ${draft.name || 'this consist'}?`, 'The locos in it are kept.', 'Delete', 'Keep', () => remove(async () => {
      await del(file);
      data.consists = data.consists.filter(c => c.file !== file);
    }));
  },
};

document.addEventListener('click', e => {
  const el = e.target.closest('button[data-a]');
  if (!el || el.disabled) return;
  if (top()?.busy && $('editor').contains(el)) return;
  actions[el.dataset.a]?.(el.dataset, el);
});
document.addEventListener('change', e => { if (e.target.matches('select[data-a]')) actions[e.target.dataset.a](e.target.dataset, e.target); });
document.addEventListener('input', e => {
  const el = e.target;
  if (el.dataset.search !== undefined) {
    search = el.value;
    const at = el.selectionStart;
    render();
    const box = $('list').querySelector('[data-search]');
    box?.focus(); box?.setSelectionRange(at, at);
  } else if (el.dataset.b) {
    const inEditor = $('editor').contains(el), v = inEditor ? top() : settingsDraft;
    const path = el.dataset.b.split('.'), last = path.pop();
    path.reduce((o, k) => o[k], v.draft)[last] = el.value;
    showErrors(v, inEditor ? $('editor') : $('list'));
  }
});
document.addEventListener('submit', e => {
  e.preventDefault();
  if (e.target.dataset.form === 'settings') saveSettings(); else save();
});
$('sheet').addEventListener('click', e => { if (e.target === $('sheet')) closeSheet(); });

// ── Watching the connection ─────────────────────────────────────────────────

let missed = 0;
async function watch() {
  try {
    const was = csConnected;
    csConnected = await request('GET', '/status') === '1';
    // It may be a different one now. Only its details are redrawn, not the form.
    if (csConnected !== was && data.cs) {
      if (csConnected) data.cs.station = (await get('/cs')).station;
      if ($('station')) $('station').innerHTML = stationFacts();
    }
    reachable = editing = true;
    missed = 0;
    if (loadError) load();
  } catch (e) {
    if (e.status === 403) {
      reachable = true; missed = 0;
      // Nothing to lose: show the "Editing is off" page
      if (!stack.some(isDirty)) { stack = []; return location.replace('/'); }
      editing = false;
    } else if (++missed >= 2) reachable = false;
  }
  drawStatus();
  setTimeout(watch, 4000);
}

load().then(watch);
