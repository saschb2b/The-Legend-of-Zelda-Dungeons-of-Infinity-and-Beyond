// Inlined before the root page asks for its first file. A link to a translated page always wins.
{
  const pages = document.currentScript.dataset.languages.split(' ');
  let choice;
  try { choice = localStorage.getItem('beyond.pageLanguage'); } catch {} // storage can be off
  if (!pages.includes(choice)) {
    for (const tag of navigator.languages || [navigator.language]) {
      const language = tag.split('-')[0].toLowerCase();
      const code = language === 'zh' ? (/-(TW|HK|MO|Hant)(-|$)/i.test(tag) ? 'zh-Hant' : 'zh-Hans')
        : language === 'pt' ? 'pt-BR' : language;
      if (pages.includes(code)) { choice = code; break; }
    }
  }
  if (choice && choice !== 'en' && pages.includes(choice) && !new URLSearchParams(location.search).has('english')) {
    location.replace(choice + '/' + location.search + location.hash);
  }
}
