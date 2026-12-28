// node engine/tests/system_database.mjs
// The browser's part of system/files.cpp, with a database that does what browsers do: it fails at first, it is closed while somebody plays, it is full, or
// it says nothing at all. Time is made up, so nobody waits. node itself has no database, so the tests in C++ never come here.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';

const source = readFileSync(new URL('../system/files.cpp', import.meta.url), 'utf8');

function code(name) {
    const definition = source.split(', ' + name + ', (')[1].split(/\n(?:EM_JS|#else)/)[0];
    return definition.slice(definition.indexOf('{'), definition.lastIndexOf('}') + 1);
}

/** One visit of the page. `stored` is what the database has, and stays for the next visit. fault() says what is wrong with it: an error, "throws", "is silent" */
class Visit {
    constructor(stored, fault = () => null) {
        Object.assign(this, {stored, fault, folder: {}, now: 0, timers: new Map(), last: 0, is_dead: false, listeners: {}, said: []});
        const visit = this;
        const FS = {
            mount() {},
            syncfs(back, done) {
                const wrong = visit.is_dead ? new Error('the connection is closed') : visit.fault();
                if (wrong === 'throws') throw new Error('it throws');
                if (wrong === 'is silent') return;
                visit.later(() => {
                    if (wrong) return done(wrong);
                    if (back) Object.assign(visit.folder, stored);
                    else {
                        for (const name of Object.keys(stored)) delete stored[name];
                        Object.assign(stored, visit.folder);
                    }
                    done(null);
                }, 5);
            },
        };
        this.document = {visibilityState: 'visible', addEventListener: (name, tell) => { visit.listeners[name] = tell; }};
        this.page = {
            Module: {}, FS, indexedDB: {}, IDBFS: {quit: () => { visit.is_dead = false; }}, UTF8ToString: path => path, document: this.document, Error,
            setTimeout: (what, after) => visit.later(what, after), clearTimeout: timer => visit.timers.delete(timer), console: {error: text => visit.said.push(text)},
        };
        this.call('open_database');
    }
    later(what, after) {
        this.timers.set(++this.last, {what, at: this.now + after});
        return this.last;
    }
    pass(time) {
        for (const end = this.now + time; ;) {
            const [timer, next] = [...this.timers].sort(([, a], [, b]) => a.at - b.at)[0] ?? [];
            if (!next || next.at > end) return void (this.now = end);
            this.timers.delete(timer);
            this.now = next.at;
            next.what();
        }
    }
    call(name) { return runInNewContext('(function(folder) ' + code(name) + ')("/saves")', this.page); }
    /** How long the game waits for the saves */
    begin() {
        while (!this.call('database_ready') && this.now < 60000) this.pass(10);
        return this.now;
    }
    write(name, text) {
        this.folder[name] = text;
        this.call('tell_database');
    }
    hide() {
        this.document.visibilityState = 'hidden';
        this.listeners.visibilitychange();
    }
    trouble() { return this.call('database_trouble'); }
}

const wrong = () => new Error('it fails');
const first = (count, fault) => () => count-- > 0 ? fault : null;

{
    const stored = {Users: 'old'}, visit = new Visit(stored);
    assert.ok(visit.begin() < 50 && visit.folder.Users === 'old', 'the players are read');
    visit.write('Users', 'new');
    visit.pass(299);
    assert.equal(stored.Users, 'old', 'several changes go together');
    visit.pass(50);
    assert.deepEqual([stored, visit.trouble(), visit.said], [{Users: 'new'}, 0, []], 'saved');
    visit.write('Users', 'newer');
    visit.hide();
    visit.pass(10);
    assert.equal(stored.Users, 'newer', 'a page that is hidden saves at once');
}
for (const fault of [wrong(), 'throws']) {
    for (const count of [1, 2]) {
        const stored = {Users: 'old'}, visit = new Visit(stored, first(count, fault));
        assert.ok(visit.begin() <= 2000 && visit.folder.Users === 'old' && visit.trouble() === 0, 'a read that fails is tried again');
        visit.write('options.ini', 'x');
        visit.pass(400);
        assert.deepEqual(stored, {Users: 'old', 'options.ini': 'x'}, 'and all is well after it');
    }
    const stored = {Users: 'old'}, visit = new Visit(stored, first(3, fault));
    assert.ok(visit.begin() <= 2000 && visit.trouble() === 2, 'the game begins without them, and hears it');
    visit.write('Users', 'of this visit');
    visit.pass(1000);
    assert.ok(visit.call('store_now'), 'whoever leaves does not wait');
    visit.hide();
    visit.pass(60000);
    assert.deepEqual([stored, visit.trouble()], [{Users: 'old'}, 2], 'what nobody could read stays as it is');
}
{
    const stored = {Users: 'old'}, visit = new Visit(stored, first(1, 'is silent'));
    assert.ok(visit.begin() < 10000 && visit.folder.Users === 'old', 'a database that never answers is asked again');
}
{
    const stored = {Users: 'old'}, visit = new Visit(stored);
    visit.begin();
    visit.is_dead = true;  // as after a long rest in the background
    visit.write('Users', 'new');
    visit.pass(1500);
    assert.deepEqual([stored.Users, visit.trouble()], ['new', 0], 'a connection that was closed is opened again');
}
for (const fault of ['is silent', 'throws', wrong()]) {
    let is_wrong = false;
    const stored = {Users: 'old'}, visit = new Visit(stored, () => is_wrong ? fault : null);
    visit.begin();
    is_wrong = true;
    visit.write('Users', 'new');
    visit.pass(1000);
    visit.write('Users', 'newer');
    visit.pass(30000);
    assert.deepEqual([stored.Users, visit.trouble()], ['old', 2], 'the game hears that nothing is saved: ' + fault);
    is_wrong = false;
    visit.write('Users', 'newest');  // "Try again"
    visit.pass(10000);
    assert.deepEqual([stored.Users, visit.trouble(), !!visit.call('store_now')], ['newest', 0, true], 'until it works again: ' + fault);
}
{
    let is_full = true;
    const stored = {Users: 'old'}, visit = new Visit(stored, () => null);
    visit.begin();
    visit.fault = () => is_full ? Object.assign(new Error('full'), {name: 'QuotaExceededError'}) : null;
    visit.write('Users', 'new');
    visit.pass(310);
    assert.deepEqual([stored.Users, visit.trouble()], ['old', 1], 'a full disk is known at once');
    is_full = false;
    visit.write('Users', 'new');
    visit.pass(310);
    assert.deepEqual([stored.Users, visit.trouble()], ['new', 0], 'with some room it works');
}
console.log('good');
