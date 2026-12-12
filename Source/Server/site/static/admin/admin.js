/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The openMerc admin app: plain JavaScript, no build step. It talks to
 * merc-server's /admin/api/ (admin_web.cpp); every change sends the
 * session's CSRF token.
 */
'use strict';

const state = { me: null };

function h(tag, attrs, ...kids) {
	const e = document.createElement(tag);
	for (const [k, v] of Object.entries(attrs || {})) {
		if (k.startsWith('on')) {
			e.addEventListener(k.slice(2), v);
		} else if (v !== undefined && v !== null && v !== false) {
			e.setAttribute(k, v === true ? '' : v);
		}
	}
	for (const k of kids.flat(Infinity)) {
		if (k !== undefined && k !== null && k !== false) {
			e.append(k instanceof Node ? k : String(k));
		}
	}
	return e;
}

async function call(method, path, body) {
	const headers = { Accept: 'application/json' };
	if (body !== undefined) {
		headers['Content-Type'] = 'application/json';
	}
	if (method !== 'GET' && state.me) {
		headers['X-CSRF-Token'] = state.me.csrf;
	}
	const r = await fetch('/admin/api/' + path, {
		method, headers, credentials: 'same-origin', body: body === undefined ? undefined : JSON.stringify(body),
	});
	const j = await r.json().catch(() => ({ error: 'HTTP ' + r.status }));
	if (r.status === 401 && path !== 'login') {
		state.me = null;
		show();
	}
	if (!r.ok) {
		throw new Error(j.error || 'HTTP ' + r.status);
	}
	return j;
}

function main(...kids) {
	document.getElementById('main').replaceChildren(...kids);
}

function loginView() {
	const msg = h('p', { class: 'error', role: 'alert' });
	const name = h('input', { name: 'name', autocomplete: 'username', required: true, autofocus: true });
	const pass = h('input', { name: 'password', type: 'password', autocomplete: 'current-password', required: true });
	const form = h('form', {
		class: 'login', onsubmit: async e => {
			e.preventDefault();
			msg.textContent = '';
			try {
				state.me = await call('POST', 'login', { name: name.value, password: pass.value });
				show();
			} catch (err) {
				msg.textContent = err.message;
				pass.value = '';
			}
		},
	}, h('label', {}, 'Name', name), h('label', {}, 'Password', pass), h('button', { class: 'primary', type: 'submit' }, 'Sign in'), msg);
	main(h('h1', {}, 'Admin'), h('p', { class: 'dim' }, 'For the staff of this server. Accounts are made with merc-server admin-user.'), form);
}

function dashboard() {
	const may = roles => state.me.role === 'admin' || roles.includes(state.me.role);
	const card = (href, title, text, roles) => may(roles) && h('a', { href }, h('b', {}, title), h('span', {}, text));
	main(h('h1', {}, 'Admin'),
		h('p', {}, 'Signed in as ', h('b', {}, state.me.name), ' (' + state.me.role + ').'),
		h('div', { class: 'cards' },
			card('#char-templates', 'Character templates', 'NPCs and monsters: view, edit, copy, delete', ['builder']),
			card('#item-templates', 'Item templates', 'Items: view, edit, copy, delete', ['builder']),
			card('#item-drivers', 'Item drivers', 'Which item templates use which driver', ['builder']),
			card('#players', 'Players', 'Player characters: view, edit, save a .moa', ['moderator']),
			card('#items', 'Items in the world', 'Every item: view', ['builder', 'moderator']),
			card('#audit', 'Audit log', 'Who changed what, and when', ['admin'])));
}

const KINDS = {
	'char-templates': { title: 'Character templates', one: 'Character template' },
	'item-templates': { title: 'Item templates', one: 'Item template' },
	players: { title: 'Players', one: 'Player' },
	items: { title: 'Items in the world', one: 'Item' },
};
const CHAR_FILTERS = [
	['', 'Characters (without Grolms, Gargoyles, Ice Gargoyles)'], ['good', 'Only with positive alignment'],
	['named', 'Only named'], ['nonmonster', 'Non monsters'], ['monsters', 'Only Grolms, Gargoyles, Ice Gargoyles'],
	['new', 'New (numbers from 1012)'], ['all', 'All'],
];
const schemas = {};

async function schemaOf(kind) {
	if (!schemas[kind]) {
		schemas[kind] = await call('GET', 'schema/' + kind);
	}
	return schemas[kind];
}

function back(href, text) {
	return h('p', {}, h('a', { href }, '← ' + text));
}

async function listView(kind, params) {
	const k = KINDS[kind];
	const isChar = kind === 'char-templates' || kind === 'players';
	const q = h('input', { type: 'search', placeholder: 'Name or number', value: params.get('q') || '' });
	const filter = kind === 'char-templates'
		? h('select', {}, CHAR_FILTERS.map(([v, t]) => h('option', { value: v, selected: (params.get('filter') || '') === v }, t)))
		: null;
	const out = h('div', {}, h('p', { class: 'dim' }, 'Loading...'));
	const offset = Number(params.get('offset') || 0);
	const go = o => {
		const p = new URLSearchParams();
		if (q.value) p.set('q', q.value);
		if (filter && filter.value) p.set('filter', filter.value);
		if (o) p.set('offset', o);
		location.hash = kind + (p.toString() ? '?' + p : '');
	};
	const form = h('form', { class: 'controls', onsubmit: e => { e.preventDefault(); go(0); } },
		filter, q, h('button', { type: 'submit' }, 'Show'));
	if (filter) {
		filter.addEventListener('change', () => go(0));
	}
	main(back('#', 'Admin'), h('h1', {}, k.title), form, out);
	const p = new URLSearchParams(params);
	p.set('limit', '500');
	const j = await call('GET', kind + '?' + p);
	const dr = isChar ? null : await drivers();
	const link = r => h('a', { href: '#' + kind + '/' + r.id }, r.name || '(no name)');
	let table;
	if (isChar) {
		table = h('table', {}, h('thead', {}, h('tr', {}, ['Nr', 'Name', 'Pos', 'Exp', 'Alignment'].map(t => h('th', {}, t)))),
			h('tbody', {}, j.rows.map(r => h('tr', {}, h('td', { class: 'num' }, r.id),
				h('td', {}, r.respawn ? h('b', {}, link(r)) : link(r), r.online ? h('span', { class: 'online' }, ' online') : ''),
				h('td', {}, r.x + ',' + r.y), h('td', { class: 'num' }, r.exp_k + 'K'), h('td', { class: 'num' }, r.alignment)))));
	} else {
		table = h('table', {}, h('thead', {}, h('tr', {}, ['Nr', 'Name', 'Price', 'Driver', 'Data 0-4'].concat(kind === 'items' ? ['Where'] : []).map(t => h('th', {}, t)))),
			h('tbody', {}, j.rows.map(r => h('tr', {}, h('td', { class: 'num' }, r.id), h('td', {}, link(r)),
				h('td', { class: 'num' }, Math.floor(r.value / 100) + 'G ' + r.value % 100 + 'S'), h('td', {}, r.driver ? h('a', { href: '#item-drivers?d=' + r.driver, title: (dr.by.get(r.driver) || {}).note || '' }, r.driver + ' ' + driverName(dr.by.get(r.driver))) : '0'),
				h('td', {}, r.data.join(', ')),
				kind === 'items' ? h('td', {}, r.carried ? 'carried by ' + r.carried : r.x + ',' + r.y) : null))));
	}
	const pages = h('p', { class: 'controls' }, j.total + ' found. ',
		offset > 0 ? h('button', { type: 'button', onclick: () => go(Math.max(0, offset - 500)) }, 'Previous') : null,
		offset + 500 < j.total ? h('button', { type: 'button', onclick: () => go(offset + 500) }, 'Next') : null);
	out.replaceChildren(pages, h('div', { class: 'table-wrap' }, table));
}

/* one field's editor: returns { el, get } */
function fieldEditor(f, value, readonly) {
	const num = (v, attrs) => h('input', Object.assign({ type: 'number', value: v, step: 1, disabled: readonly, class: 'n' }, attrs || {}));
	if (f.kind === 'num') {
		const input = num(value);
		if (!f.bits) {
			return { el: input, get: () => Number(input.value) };
		}
		const on = (v, bit) => Math.floor(v / 2 ** bit) % 2 === 1;
		const set = (v, bit, want) => on(v, bit) === want ? v : want ? v + 2 ** bit : v - 2 ** bit;
		const label = b => b.name.replace(/^(CF|IF|KIN)_/, '');
		const grouped = new Set((f.groups || []).flatMap(g => g.bits));
		const sync = [];       /* redraws a control from the number */

		/* bits of which only one may be set (gender, race): radio buttons with "none" */
		const groups = (f.groups || []).map(g => {
			const name = 'g' + (fieldEditor.n = (fieldEditor.n || 0) + 1);
			const opts = [{ bit: -1, name: 'none', note: '' }].concat(g.bits.map(bit => f.bits.find(b => b.bit === bit)));
			const radios = opts.map(b => {
				const r = h('input', { type: 'radio', name, disabled: readonly });
				r.addEventListener('change', () => {
					let v = Number(input.value);
					g.bits.forEach(bit => { v = set(v, bit, bit === b.bit); });
					input.value = v;
				});
				sync.push(v => { r.checked = b.bit < 0 ? g.bits.every(bit => !on(v, bit)) : on(v, b.bit); });
				return h('label', { class: 'bit', title: b.note }, r, ' ' + (b.bit < 0 ? 'none' : label(b)));
			});
			return h('fieldset', { class: 'bits' }, h('legend', {}, g.name), radios);
		});
		const boxes = f.bits.filter(b => !grouped.has(b.bit)).map(b => {
			const box = h('input', { type: 'checkbox', disabled: readonly });
			box.addEventListener('change', () => { input.value = set(Number(input.value), b.bit, box.checked); });
			sync.push(v => { box.checked = on(v, b.bit); });
			return h('label', { class: 'bit', title: b.note }, box, ' ' + label(b));
		});
		const redraw = () => sync.forEach(s => s(Number(input.value)));
		input.addEventListener('input', redraw);
		redraw();
		return { el: h('div', {}, input, groups, h('div', { class: 'bits' }, boxes)), get: () => Number(input.value) };
	}
	if (f.kind === 'str') {
		const input = h('input', { type: 'text', value, maxlength: f.size - 1, disabled: readonly, class: 'wide' });
		return { el: input, get: () => input.value };
	}
	if (f.kind === 'raw') {
		const rows = Array.isArray(value) ? value : [value];
		const inputs = rows.map(v => h('input', { type: 'text', value: v, maxlength: (f.row_size || f.size) - 1, disabled: readonly, class: 'wide' }));
		const el = h('table', { class: 'grid' }, inputs.map((inp, i) => h('tr', {}, h('th', {}, f.labels ? '[' + i + '] ' + f.labels[i] : '[' + i + ']'), h('td', {}, inp))));
		return { el, get: () => Array.isArray(value) ? inputs.map(i => i.value) : inputs[0].value };
	}
	/* arrays */
	const flat = value.flat();
	const inputs = flat.map(v => num(v));
	let el;
	if (f.cols < f.count) {
		const rows = f.count / f.cols;
		el = h('table', { class: 'grid' },
			f.col_labels ? h('tr', {}, h('th', {}), f.col_labels.map(c => h('th', {}, c))) : null,
			Array.from({ length: rows }, (_, r) => h('tr', {}, h('th', {}, f.row_labels ? f.row_labels[r] || '[' + r + ']' : '[' + r + ']'),
				inputs.slice(r * f.cols, (r + 1) * f.cols).map(i => h('td', {}, i)))));
	} else if (f.labels && f.count <= 6) {
		el = h('table', { class: 'grid' }, h('tr', {}, f.labels.map(l => h('th', {}, l))), h('tr', {}, inputs.map(i => h('td', {}, i))));
	} else if (f.labels) {
		el = h('table', { class: 'grid' }, inputs.map((inp, i) => h('tr', { class: /^(Unused|Reserved)$/.test(f.labels[i]) ? 'dim' : null },
			h('th', {}, '[' + i + '] ' + (f.labels[i] || '')), h('td', {}, inp))));
	} else {
		el = h('div', { class: 'row-inputs' }, inputs);
	}
	return {
		el, get: () => {
			const v = inputs.map(i => Number(i.value));
			return f.cols < f.count ? Array.from({ length: f.count / f.cols }, (_, r) => v.slice(r * f.cols, (r + 1) * f.cols)) : v;
		},
	};
}

const FOLDED = /^(skill|data|text_slots|item|worn|spell|depot|future\d?|enemy)$/;

async function recordView(kind, id) {
	const k = KINDS[kind];
	const [schema, rec] = await Promise.all([schemaOf(kind), call('GET', kind + '/' + id)]);
	const readonly = !schema.writable;
	const editors = {};
	const msg = h('p', { role: 'status' });
	const rows = schema.fields.map(f => {
		const ed = fieldEditor(f, rec.fields[f.name], readonly);
		editors[f.name] = ed;
		const body = h('div', { class: 'field' }, h('label', { class: 'fname' }, f.name), ed.el);
		return FOLDED.test(f.name) ? h('details', {}, h('summary', {}, f.name), ed.el) : body;
	});
	const save = async () => {
		const fields = {};
		for (const f of schema.fields) {
			const v = editors[f.name].get();
			if (JSON.stringify(v) !== JSON.stringify(rec.fields[f.name])) {
				fields[f.name] = v;
			}
		}
		if (!Object.keys(fields).length) {
			msg.className = 'dim';
			msg.textContent = 'Nothing changed.';
			return;
		}
		try {
			const r = await call('PUT', kind + '/' + id, { fields });
			Object.assign(rec.fields, r.fields);
			msg.className = 'ok';
			msg.textContent = 'Saved: ' + Object.keys(fields).join(', ') + '.';
		} catch (e) {
			msg.className = 'error';
			msg.textContent = e.message;
		}
	};
	const actions = h('div', { class: 'controls sticky' },
		!readonly ? h('button', { class: 'primary', type: 'button', onclick: save }, 'Save') : h('span', { class: 'dim' }, 'Read only.'),
		schema.templates ? h('button', {
			type: 'button', onclick: async () => {
				try {
					const r = await call('POST', kind + '/' + id + '/copy');
					location.hash = kind + '/' + r.id;
				} catch (e) {
					msg.className = 'error';
					msg.textContent = e.message;
				}
			},
		}, 'Copy') : null,
		schema.templates ? h('button', {
			type: 'button', onclick: async () => {
				if (!confirm('Delete ' + kind.replace(/s$/, '').replace('-', ' ') + ' ' + id + ' (' + rec.fields.name + ')?')) {
					return;
				}
				try {
					await call('DELETE', kind + '/' + id);
					location.hash = kind;
				} catch (e) {
					msg.className = 'error';
					msg.textContent = e.message;
				}
			},
		}, 'Delete') : null,
		kind === 'players' ? h('a', { href: '/admin/api/players/' + id + '/moa', download: '' }, 'Save MOA') : null,
		msg);
	main(back('#' + kind, k.title), h('h1', {}, k.one + ' ' + id + ': ' + (rec.fields.name || '(no name)')), actions, h('div', { class: 'record' }, rows));
	if (kind === 'item-templates' || kind === 'items') {
		driverHelp(await drivers(), editors, readonly);
	}
}

/* the item editors: the driver by name, and what each data[] slot means for it */
function driverHelp(dr, editors, readonly) {
	const drv = editors.driver && editors.driver.el;
	const data = editors.data && editors.data.el;
	if (!drv || drv.tagName !== 'INPUT') {
		return;
	}
	const select = h('select', { disabled: readonly }, h('option', { value: '' }, 'other number'),
		dr.list.filter(d => d.name).map(d => h('option', { value: d.driver }, d.driver + ' ' + driverName(d) + (d.note ? ' (' + d.note + ')' : ''))));
	const about = h('a', {});
	const inputs = data ? Array.from(data.querySelectorAll('input')) : [];
	const labels = inputs.map((inp, i) => {
		const l = h('span', { class: 'slot-note' });
		const cell = h('div', { class: 'slot' });
		inp.replaceWith(cell); /* first take its place, then move it in */
		cell.append(h('span', { class: 'dim' }, '[' + i + '] '), inp, ' ', l);
		return l;
	});
	if (data && inputs.length) {
		data.classList.add('slots');
	}
	const redraw = () => {
		const nr = Number(drv.value);
		const d = dr.by.get(nr);
		select.value = d && d.name ? String(nr) : '';
		about.href = '#item-drivers?d=' + nr;
		about.textContent = nr ? 'about driver ' + nr : '';
		const ls = slotLabels(dr, nr, labels.length);
		labels.forEach((l, i) => {
			l.textContent = ls[i] || 'unused';
			l.className = 'slot-note' + (ls[i] ? '' : ' dim');
		});
	};
	select.addEventListener('change', () => {
		if (select.value !== '') {
			drv.value = select.value;
			redraw();
		}
	});
	drv.addEventListener('input', redraw);
	drv.after(' ', select, ' ', about);
	redraw();
}

/* the item drivers (names, what they do, data slots), fetched once */
let driverCache = null;
async function drivers() {
	if (!driverCache) {
		const j = await call('GET', 'item-drivers');
		driverCache = { list: j.drivers, general: j.general, by: new Map(j.drivers.map(d => [d.driver, d])) };
	}
	return driverCache;
}
const driverName = d => d && d.name ? d.name.replace(/^IDR_/, '').toLowerCase() : 'unnamed';

/* what each data[] slot means for driver nr; a slot the driver doesn't use
   shows what it means for some items (recall items, hidden items) */
function slotLabels(dr, nr, count) {
	const d = dr.by.get(nr);
	const labels = Array.from({ length: count }, () => '');
	(d ? d.slots : []).forEach(s => {
		if (s.slot < count) {
			labels[s.slot] = s.name.replace(/^IDD_/, '').toLowerCase() + (s.note ? ': ' + s.note : '');
		}
	});
	dr.general.forEach(g => {
		if (g.slot < count && !labels[g.slot]) {
			labels[g.slot] = '(' + g.applies + ') ' + g.name.replace(/^IDD_/, '').toLowerCase() + (g.note ? ': ' + g.note : '');
		}
	});
	return labels;
}

async function driversView(params) {
	const dr = await drivers();
	const want = params.get('d');
	const q = h('input', { type: 'search', placeholder: 'Filter: name, number, what it does, template', value: params.get('q') || '' });
	const rows = dr.list.map(d => {
		const detail = h('tr', { class: 'detail', hidden: true }, h('td', { colspan: 5 },
			d.slots.length
				? h('table', { class: 'grid' }, h('tr', {}, h('th', {}, 'data[]'), h('th', {}, 'name'), h('th', {}, 'meaning')),
					d.slots.map(s => h('tr', {}, h('td', { class: 'num' }, s.slot), h('td', {}, h('code', {}, s.name)), h('td', {}, s.note))))
				: h('p', { class: 'dim' }, 'No data slots named for this driver.'),
			d.templates.length
				? h('p', {}, h('b', {}, 'Templates: '), d.templates.map((t, i) => [i ? ', ' : '', h('a', { href: '#item-templates/' + t.id }, t.name + ' (' + t.id + ')')]))
				: h('p', { class: 'dim' }, 'No template uses it.')));
		const row = h('tr', { class: 'driver' + (d.templates.length || d.items ? '' : ' dim'), onclick: () => { detail.hidden = !detail.hidden; } },
			h('td', { class: 'num' }, d.driver), h('td', {}, h('code', {}, d.name || '(unnamed)')), h('td', {}, d.note),
			h('td', { class: 'num' }, d.templates.length), h('td', { class: 'num' }, d.items));
		const text = (d.driver + ' ' + d.name + ' ' + d.note + ' ' + d.templates.map(t => t.name + ' ' + t.id).join(' ')).toLowerCase();
		if (want !== null && Number(want) === d.driver) {
			detail.hidden = false;
		}
		return { d, row, detail, text };
	});
	const count = h('span', { class: 'dim' });
	const apply = () => {
		const words = q.value.toLowerCase().split(/\s+/).filter(Boolean);
		let n = 0;
		rows.forEach(r => {
			const show = words.every(w => r.text.includes(w));
			r.row.hidden = !show;
			if (!show) {
				r.detail.hidden = true;
			}
			n += show;
		});
		count.textContent = n + ' of ' + rows.length + ' drivers. Click a row for its data slots and templates.';
	};
	q.addEventListener('input', apply);
	const general = dr.general.length ? h('details', {}, h('summary', {}, 'Data slots of no single driver'),
		h('table', { class: 'grid' }, dr.general.map(g => h('tr', {}, h('td', { class: 'num' }, g.slot), h('td', {}, h('code', {}, g.name)),
			h('td', {}, g.note), h('td', { class: 'dim' }, g.applies))))) : null;
	main(back('#', 'Admin'), h('h1', {}, 'Item drivers'),
		h('p', { class: 'dim' }, 'An item template\'s driver decides what its items do (use, step on, expire, look); what its data[] slots mean depends on the driver.'),
		h('div', { class: 'controls' }, q, ' ', count),
		h('div', { class: 'table-wrap' }, h('table', { class: 'drivers' },
			h('thead', {}, h('tr', {}, ['Nr', 'Name', 'What it does', 'Templates', 'In the world'].map(t => h('th', {}, t)))),
			h('tbody', {}, rows.map(r => [r.row, r.detail])))),
		general);
	apply();
	if (want !== null) {
		const r = rows.find(x => x.d.driver === Number(want));
		if (r) {
			setTimeout(() => r.row.scrollIntoView({ block: 'center' }), 0);
		}
	}
}

async function auditView(params) {
	const offset = Number(params.get('offset') || 0);
	const j = await call('GET', 'audit?offset=' + offset + '&limit=200');
	const show = v => v === null ? '' : h('code', {}, JSON.stringify(v));
	main(back('#', 'Admin'), h('h1', {}, 'Audit log'),
		h('p', { class: 'controls' }, j.total + ' entries. ',
			offset > 0 ? h('a', { href: '#audit?offset=' + Math.max(0, offset - 200) }, 'Newer') : null, ' ',
			offset + 200 < j.total ? h('a', { href: '#audit?offset=' + (offset + 200) }, 'Older') : null),
		h('div', { class: 'table-wrap' }, h('table', {},
			h('thead', {}, h('tr', {}, ['When (UTC)', 'Who', 'What', 'Which', 'Before', 'After'].map(t => h('th', {}, t)))),
			h('tbody', {}, j.rows.map(r => h('tr', {}, h('td', {}, r.at), h('td', {}, r.user), h('td', {}, r.action), h('td', {}, r.target),
				h('td', { class: 'json' }, show(r.before)), h('td', { class: 'json' }, show(r.after))))))));
}

async function route() {
	if (!state.me) {
		return;
	}
	const [path, query] = location.hash.slice(1).split('?');
	const params = new URLSearchParams(query || '');
	const parts = path.split('/');
	try {
		if (KINDS[parts[0]] && parts[1]) {
			await recordView(parts[0], parts[1]);
		} else if (KINDS[parts[0]]) {
			await listView(parts[0], params);
		} else if (parts[0] === 'item-drivers') {
			await driversView(params);
		} else if (parts[0] === 'audit') {
			await auditView(params);
		} else {
			dashboard();
		}
	} catch (e) {
		if (state.me) {
			main(back('#', 'Admin'), h('p', { class: 'error' }, e.message));
		}
	}
	window.scrollTo(0, 0);
}

function show() {
	const signed = !!state.me;
	document.getElementById('who').hidden = !signed;
	document.getElementById('who-name').textContent = signed ? state.me.name + ' (' + state.me.role + ')' : '';
	if (!signed) {
		loginView();
		return;
	}
	route();
}

window.addEventListener('hashchange', route);

document.addEventListener('DOMContentLoaded', async () => {
	document.getElementById('logout').addEventListener('click', async () => {
		try {
			await call('POST', 'logout');
		} finally {
			state.me = null;
			show();
		}
	});
	try {
		state.me = await call('GET', 'me');
	} catch (e) {
		state.me = null;
	}
	show();
});
