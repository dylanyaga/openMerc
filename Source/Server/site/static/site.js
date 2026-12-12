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
 * The live pages of the openMerc site: elements with data-view are filled
 * from merc-server's JSON API (/api/...). Plain JavaScript, no build step.
 *
 *   data-view="players" data-api="who" [data-extra="ppm" data-extra-label="..."] [data-empty="..."]
 *   data-view="status" | "character" | "rankings" | "hog" | "effects"
 *   data-refresh="30"  reload every 30 seconds
 */
'use strict';

/* the rank names, as the server has them (helper.cpp rank_name) */
const RANKS = [
	'Private', 'Private First Class', 'Lance Corporal', 'Corporal', 'Sergeant', 'Staff Sergeant',
	'Master Sergeant', 'First Sergeant', 'Sergeant Major', 'Second Lieutenant', 'First Lieutenant',
	'Captain', 'Major', 'Lieutenant Colonel', 'Colonel', 'Brigadier General', 'Major General',
	'Lieutenant General', 'General', 'Field Marshal', 'Knight of openMerc', 'Baron of openMerc',
	'Earl of openMerc', 'Warlord of openMerc',
];

async function api(path) {
	const r = await fetch('/api/' + path, { headers: { Accept: 'application/json' } });
	if (!r.ok && r.status !== 404) {
		throw new Error('HTTP ' + r.status);
	}
	return r.json();
}

/* h('td', {class: 'num'}, 'text', childNode, ...) */
function h(tag, attrs, ...kids) {
	const e = document.createElement(tag);
	for (const [k, v] of Object.entries(attrs || {})) {
		if (v !== undefined && v !== null) {
			e.setAttribute(k, v);
		}
	}
	for (const k of kids.flat()) {
		if (k !== undefined && k !== null && k !== false) {
			e.append(k instanceof Node ? k : String(k));
		}
	}
	return e;
}

function nodata(el) {
	el.replaceChildren(h('p', { class: 'dim' }, 'The game server is not answering right now. Please try again in a moment.'));
}

function table(head, rows, numeric) {
	return h('div', { class: 'table-wrap' },
		h('table', {},
			h('thead', {}, h('tr', {}, head.map((t, i) => h('th', numeric.includes(i) ? { class: 'num' } : {}, t)))),
			h('tbody', {}, rows.map(r => h('tr', {}, r.map((c, i) => h('td', numeric.includes(i) ? { class: 'num' } : {}, c)))))));
}

function playerTable(players, extra, extraLabel, empty) {
	if (!players.length) {
		return h('p', { class: 'dim' }, empty || 'Nobody here.');
	}
	const head = ['Name', 'Race', 'Rank', 'Online'].concat(extra ? [extraLabel] : []);
	const rows = players.map(p => [
		h('a', { href: 'character.html?cn=' + p.cn }, p.name), p.race, p.rank,
		p.active ? h('span', { class: 'online' }, 'Yes') : h('span', { class: 'dim' }, 'No'),
	].concat(extra ? [p[extra].toLocaleString()] : []));
	return table(head, rows, extra ? [4] : []);
}

const views = {
	async players(el) {
		const d = el.dataset;
		const j = await api(d.api);
		el.replaceChildren(playerTable(j.players, d.extra, d.extraLabel, d.empty));
	},

	async status(el) {
		const s = await api('status');
		const day = n => n + (n % 100 >= 11 && n % 100 <= 13 ? 'th' : ['th', 'st', 'nd', 'rd'][n % 10] || 'th');
		const up = s.uptime_seconds;
		const uptime = Math.floor(up / 86400) + 'd ' + Math.floor(up / 3600) % 24 + 'h ' + Math.floor(up / 60) % 60 + 'm';
		const moon = { new: 'New Moon tonight!', growing: 'The Moon is growing.', full: 'Full Moon tonight!', dwindling: 'The Moon is dwindling.' };
		const fact = (value, label) => h('div', { class: 'fact' }, h('b', {}, value), h('span', {}, label));
		const pct = v => v.toFixed(0) + '%';
		el.replaceChildren(
			h('p', {}, 'Today is the ' + day(s.day) + ' day of the Year ' + s.year + '. It is ' + s.time +
				' Astonian Standard Time. ' + moon[s.moon]),
			h('div', { class: 'facts' },
				fact(s.players_online, 'players online'),
				fact(s.players_average.toFixed(2), 'players online on average'),
				fact(s.waiting > 0 ? s.waiting : s.free_slots, s.waiting > 0 ? 'waiting to log in' : 'free player slots'),
				fact(uptime, 'uptime'),
				fact(s.characters.toLocaleString(), 'characters (' + pct(s.characters_percent) + ')'),
				fact(s.awake.toLocaleString(), 'awake (' + pct(s.awake_percent) + ')'),
				fact(s.items.toLocaleString(), 'items (' + pct(s.items_percent) + ')'),
				fact(s.effects.toLocaleString(), 'effects (' + pct(s.effects_percent) + ')'),
				fact(s.cpu_current + '%', 'CPU now (' + s.cpu_average.toFixed(2) + '% on average)'),
				fact(s.traffic_gb.toFixed(3) + ' GB', 'traffic (' + s.traffic_percent.toFixed(2) + '% of ' +
					s.traffic_allowed_gb.toFixed(1) + ' GB allowed)')),
			h('p', { class: 'online' }, 'The server is up.'));
	},

	async character(el) {
		const cn = new URLSearchParams(location.search).get('cn');
		const c = cn ? await api('char/' + encodeURIComponent(cn)) : { error: true };
		if (c.error) {
			el.replaceChildren(h('p', {}, 'There is no such player.'));
			return;
		}
		document.title = c.name + ' - openMerc';
		const He = c.gender === 'he' ? 'He' : 'She';
		const kids = [h('h1', {}, c.name), h('p', { class: 'subtitle' }, c.rank), h('p', {}, c.description)];
		if (!c.god) {
			const story = [c.name + ' died ' + c.deaths + ' times, was saved by the gods ' + c.saves +
				' times and solved ' + c.labyrinth + ' parts of the Labyrinth.',
				He + ' is said to be ' + c.bravery + '.'];
			if (c.wealth) {
				story.push('Rumor has it ' + c.name + ' is ' + c.wealth + '.');
			}
			if (c.purple_kills !== undefined) {
				story.push(He + ' is a follower of the Purple One and killed ' + c.purple_kills + ' fellow players.');
			}
			kids.push(h('p', {}, story.join(' ')));
		} else {
			kids.push(h('p', { class: 'dim' }, c.name + ' is one of the gods.'));
		}
		el.replaceChildren(...kids);
	},

	async rankings(el) {
		const tabs = [
			{ id: 'top', label: 'Top players', api: 'top' },
			{ id: 'xtop', label: 'Experience per minute', api: 'xtop', extra: 'ppm', extraLabel: 'Exp/min', ranked: true },
			{ id: 'dtop', label: 'Fewest deaths', api: 'dtop', extra: 'deaths_saves', extraLabel: 'Deaths + saves', ranked: true },
			{ id: 'gods', label: 'Gods', api: 'gods', empty: 'Despair: there are no gods!' },
			{ id: 'staff', label: 'Staff', api: 'staff', empty: 'No staffers yet.' },
		];
		const bar = h('div', { class: 'tabs', role: 'tablist' });
		const rank = h('select', { 'aria-label': 'Rank' },
			h('option', { value: '0' }, 'All ranks'),
			RANKS.slice(1).map((r, i) => h('option', { value: String(i + 1) }, r)));
		const controls = h('div', { class: 'controls' }, h('label', {}, 'Only rank: '), rank);
		const out = h('div', { role: 'tabpanel' });
		let current = tabs.find(t => '#' + t.id === location.hash) || tabs[0];

		async function show() {
			for (const b of bar.children) {
				b.setAttribute('aria-selected', b.dataset.id === current.id ? 'true' : 'false');
			}
			controls.hidden = !current.ranked;
			const path = current.api + (current.ranked && rank.value !== '0' ? '?rank=' + rank.value : '');
			try {
				const j = await api(path);
				out.replaceChildren(playerTable(j.players, current.extra, current.extraLabel, current.empty));
			} catch (e) {
				nodata(out);
			}
		}
		for (const t of tabs) {
			bar.append(h('button', { type: 'button', role: 'tab', 'data-id': t.id }, t.label));
		}
		bar.addEventListener('click', e => {
			const id = e.target.dataset && e.target.dataset.id;
			if (id) {
				current = tabs.find(t => t.id === id);
				history.replaceState(null, '', '#' + id);
				show();
			}
		});
		rank.addEventListener('change', show);
		el.replaceChildren(bar, controls, out);
		await show();
	},

	async hog(el) {
		const j = await api('hog');
		el.replaceChildren(table(['Nr', 'Name', 'Time'], j.characters.map(c => [c.cn, c.name, c.time.toLocaleString()]), [0, 2]));
	},

	async effects(el) {
		const j = await api('effects');
		el.replaceChildren(j.effects.length
			? table(['Nr', 'Type', 'Duration', 'Data'], j.effects.map(e => [e.nr, e.type, e.duration, e.data.join(', ')]), [0, 1, 2])
			: h('p', { class: 'dim' }, 'No active effects.'));
	},
};

async function fill(el) {
	try {
		await views[el.dataset.view](el);
	} catch (e) {
		nodata(el);
	}
}

document.addEventListener('DOMContentLoaded', () => {
	for (const el of document.querySelectorAll('[data-view]')) {
		fill(el);
		const every = Number(el.dataset.refresh);
		if (every > 0) {
			setInterval(() => fill(el), every * 1000);
		}
	}
});
