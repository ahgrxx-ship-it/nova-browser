chrome.storage.local.get({visits:0}).then(({visits})=>{
  document.getElementById("proof").textContent=`MV3 extension running. Synthetic fixture visits: ${visits}`;
});