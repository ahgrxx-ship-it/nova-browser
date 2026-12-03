// Mundo aislado: relee el atributo DOM del script MAIN y el estado del <video>,
// y los envia a 127.0.0.1:8977/save.
(function () {
  function send(s) {
    try {
      fetch("http://127.0.0.1:8977/save?d=" + encodeURIComponent(s)).catch(function () {});
    } catch (e) {}
  }

  var lastCodec = "";
  var lastVideo = "";
  var lastFrames = "";
  setInterval(function () {
    var el = document.documentElement;
    var codec = el ? el.getAttribute("data-nort-codec") || "" : "";
    if (codec && codec !== lastCodec) {
      lastCodec = codec;
      send("codec " + codec);
    }
    var v = document.querySelector("video");
    if (v) {
      var st = v.videoWidth + "x" + v.videoHeight +
        " t=" + v.currentTime.toFixed(1) +
        " paused=" + v.paused +
        " src=" + (v.currentSrc || "").slice(0, 5) +
        " ready=" + v.readyState;
      if (st !== lastVideo) {
        lastVideo = st;
        send("video " + st);
      }
      try {
        var q = v.getVideoPlaybackQuality();
        var fl = "frames dropped=" + q.droppedVideoFrames +
          " total=" + q.totalVideoFrames + " t=" + v.currentTime.toFixed(1);
        if (fl !== lastFrames) {
          lastFrames = fl;
          send(fl);
        }
      } catch (e) {}
    }
  }, 3000);

  send("probe installed ua=" + navigator.userAgent);
})();
