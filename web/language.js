// Inlined before the root page asks for its first file. A link to a translated page always wins.
{
  const pages = document.currentScript.dataset.languages.split(' ');
  // If saving failed, the English link asks for English on this visit.
  let choice = new URLSearchParams(location.search).has('english') ? 'en' : null;
  try {
    choice ||= localStorage.getItem('beyond.pageLanguage');
  } catch {
    // The browser may have blocked storage altogether.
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
  if (choice !== 'en') {
    document.documentElement.dataset.leaving = choice;
    location.replace(choice + '/' + location.search + location.hash);
  }
}
