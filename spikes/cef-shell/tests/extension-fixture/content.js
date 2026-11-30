chrome.runtime.sendMessage("fixture-visit", result => {
  if (chrome.runtime.lastError || !result || !Number.isSafeInteger(result.visits)) return;
  const badge = document.createElement("p");
  badge.id = "nort-extension-proof";
  badge.textContent = `NORT extension active · service worker + storage · visit ${result.visits}`;
  badge.style.cssText = "position:fixed;bottom:16px;left:16px;z-index:2147483647;background:#20232e;color:white;padding:12px 18px;border-radius:12px;font:14px system-ui";
  document.body.append(badge);
});