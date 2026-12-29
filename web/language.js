// Inlined before the root page asks for its first file. A link to a translated page always wins.
{
  const pages = document.currentScript.dataset.languages.split(' ');
  let choice;
  try {
    choice = localStorage.getItem('beyond.pageLanguage');
  } catch {
    // When storage is off, the English link can still ask for English on this visit.
    if (new URLSearchParams(location.search).has('english')) choice = 'en';
  }
  if (!pages.includes(choice)) {
    choice = 'en';
    for (const tag of navigator.languages || [navigator.language]) {
      const language = tag.split('-')[0].toLowerCase();
      const code = language === 'zh' ? (/-(TW|HK|MO|Hant)(-|$)/i.test(tag) ? 'zh-Hant' : 'zh-Hans')
        : language === 'pt' ? 'pt-BR' : language;
      if (pages.includes(code)) { choice = code; break; }
    }
  }
  if (choice !== 'en') location.replace(choice + '/' + location.search + location.hash);
}
