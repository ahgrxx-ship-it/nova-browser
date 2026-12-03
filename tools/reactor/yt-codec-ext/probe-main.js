// Mundo MAIN: intercepta MediaSource.addSourceBuffer (ahi vive el codec elegido)
// y lo publica en un atributo DOM que el script aislado relee y reenvia.
(function () {
  var rec = [];
  try {
    var orig = MediaSource.prototype.addSourceBuffer;
    MediaSource.prototype.addSourceBuffer = function (type) {
      var v = document.querySelector("video");
      var res = v && v.videoWidth ? v.videoWidth + "x" + v.videoHeight : "?";
      var t = v ? v.currentTime.toFixed(1) : "?";
      rec.push("addSourceBuffer " + type + " [res=" + res + " t=" + t + "]");
      return orig.call(this, type);
    };
  } catch (e) {
    rec.push("patch-ERROR " + e.message);
  }
  setInterval(function () {
    var el = document.documentElement;
    if (!el) return;
    var val = rec.join(" || ").slice(0, 1500);
    if (el.getAttribute("data-nort-codec") !== val) {
      el.setAttribute("data-nort-codec", val);
    }
  }, 500);
})();
