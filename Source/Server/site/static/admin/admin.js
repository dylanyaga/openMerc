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
	for (const k of kids.flat()) {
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
			card('#item-templates', 'Item templates', 'Items: view, edit, copy, delete; drivers', ['builder']),
			card('#players', 'Players', 'Player characters: view, edit, save a .moa', ['moderator']),
			card('#items', 'Items in the world', 'Every item: view', ['builder', 'moderator']),
			card('#audit', 'Audit log', 'Who changed what, and when', ['admin'])),
		h('p', { class: 'dim' }, 'The editors are being built.'));
}

function show() {
	const signed = !!state.me;
	document.getElementById('who').hidden = !signed;
	document.getElementById('who-name').textContent = signed ? state.me.name + ' (' + state.me.role + ')' : '';
	if (!signed) {
		loginView();
		return;
	}
	dashboard();
}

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
