// The whole machine, gzip + base64, expanded here and then run.
//
// Why not just paste the minified code?  Because the payload has to be handed
// to a deploy step as text: gzip+base64 is 23.6KB where the code itself is
// 45.5KB, and base64 is checksummed by the gzip frame -- a single altered
// character makes the inflate fail loudly instead of half-booting a desktop.
//
// DecompressionStream is in every browser that can run the rest of this page
// (Chrome 80+, Firefox 113+, Safari 16.4+).  Where it is missing we say so in
// the page rather than showing an empty canvas.
(function () {
  'use strict';
  var B64 = "__B64__";
  var screen = document.getElementById('screen');
  function fail(why) {
    var p = document.createElement('p');
    p.style.cssText = 'color:#FF6A5A;font:12px ui-monospace,monospace;max-width:640px;text-align:center;line-height:1.6';
    p.textContent = 'foxxyOS could not start: ' + why;
    if (screen && screen.parentNode) screen.parentNode.appendChild(p);
  }
  if (typeof DecompressionStream !== 'function') {
    fail('this browser has no DecompressionStream (needs Chrome 80+, Firefox 113+ or Safari 16.4+)');
    return;
  }
  // Start inside a promise so invalid base64 and synchronous stream errors
  // reach the same visible failure path as an invalid gzip frame.
  Promise.resolve().then(function () {
    var bin = atob(B64);
    var bytes = new Uint8Array(bin.length);
    for (var i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    var stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    return new Response(stream).text();
  }).then(function (code) {
    // The bundle is a 'use strict' IIFE that installs window.FOXY and boots.
    var s = document.createElement('script');
    s.textContent = code;
    document.body.appendChild(s);
    if (!window.FOXY) fail('the bundle ran but installed no machine');
  }).catch(function (e) {
    // a truncated or altered payload lands exactly here
    fail('the built-in bundle did not decompress (' + e.message + ')');
  });
})();
