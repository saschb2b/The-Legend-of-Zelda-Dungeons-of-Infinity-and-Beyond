// The page chooses a language before the game starts, from the same tags as language_texts.cpp.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';

const source = readFileSync(new URL('../../platforms/browser/page.js', import.meta.url), 'utf8');
const WORDS = Object.fromEntries(['en', 'he', 'zh-Hant', 'zh-Hans', 'ko', 'ru', 'it', 'nl', 'pl', 'tr', 'ja'].map(code => [code, {}]));
const document = {documentElement: {}, querySelectorAll: () => []};
const speak = runInNewContext(source.slice(source.indexOf('let language ='), source.indexOf('speak(navigator.')) + '\nspeak', {WORDS, document});
function check(name, code) {
    speak([name, 'en']);
    assert.equal(document.documentElement.lang, code, name);
}
for (const name of ['zh_CN', 'zh_SG', 'zh-Hans', 'zh-Hans-HK', 'zh']) check(name, 'zh-Hans');
for (const name of ['zh_TW', 'zh_HK', 'zh_MO', 'zh-Hant', 'zh-Hant-CN', 'zh_TW.UTF-8']) check(name, 'zh-Hant');
for (const code of ['ko', 'ru', 'it', 'nl', 'pl', 'tr', 'ja']) check(code, code);
check('he-IL', 'he');
assert.equal(document.documentElement.dir, 'rtl');
check('nl_BE', 'nl');
assert.equal(document.documentElement.dir, 'ltr');
check('xx', 'en');
