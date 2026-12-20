// Fetch each asset listed in manifest.json into the virtual filesystem.
function mmLoadAssets() {
    addRunDependency('assets');
    var fail = function (e) { Module.setStatus('Error: ' + e); };
    fetch('manifest.json').then(function (r) {
        if (!r.ok) throw new Error('manifest.json: ' + r.status);
        return r.json();
    }).then(function (files) {
        var done = 0;
        return Promise.all(files.map(function (f) {
            return fetch(f).then(function (r) {
                if (!r.ok) throw new Error(f + ': ' + r.status);
                return r.arrayBuffer();
            }).then(function (buf) {
                var i = f.lastIndexOf('/');
                FS.createPath('/', f.slice(0, i), true, true);
                FS.createDataFile('/' + f.slice(0, i), f.slice(i + 1), new Uint8Array(buf), true, false, true);
                Module.setStatus('Loading ' + (++done) + ' / ' + files.length);
            });
        }));
    }).then(function () {
        var face = new FontFace('MMFraktur', FS.readFile('/pack/fonts/UnifrakturMaguntia-Book.ttf'));
        return face.load().then(function () { document.fonts.add(face); });
    }).then(function () { removeRunDependency('assets'); }, fail);
}

// Mount IndexedDB-backed storage for saves before main() runs.
Module.preRun = Module.preRun || [];
Module.preRun.push(mmLoadAssets);
Module.preRun.push(function () {
    FS.mkdir('/libsdl');
    FS.mount(IDBFS, {}, '/libsdl');
    addRunDependency('idbfs');
    FS.syncfs(true, function () { removeRunDependency('idbfs'); });
});
