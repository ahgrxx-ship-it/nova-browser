chrome.runtime.onMessage.addListener((message, sender, reply) => {
  if (message !== "fixture-visit" || !sender.url?.startsWith("http://127.0.0.1:")) return false;
  chrome.storage.local.get({visits: 0}).then(({visits}) => {
    const count = Number.isSafeInteger(visits) && visits >= 0 ? visits + 1 : 1;
    return chrome.storage.local.set({visits: count}).then(() => reply({visits: count}));
  }).catch(() => reply({failed: true}));
  return true;
});