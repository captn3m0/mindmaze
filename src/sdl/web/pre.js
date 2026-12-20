// Browser audio: music streams through <audio>, effects decode on first play. Needs OGG Vorbis support.
Module.mmAudio = (function () {
    var probe = document.createElement('audio');
    var ok = !!probe.canPlayType && probe.canPlayType('audio/ogg; codecs="vorbis"') !== '';
    var ctx = null, bufs = {}, voices = {}, music = null, ended = true, blocked = false;
    function unlock() {
        if (ctx && ctx.state === 'suspended') ctx.resume();
        if (music && blocked) music.play().then(function () { blocked = false; }, function () {});
    }
    ['pointerdown', 'keydown', 'touchend'].forEach(function (e) { window.addEventListener(e, unlock, true); });
    function load(name) {
        if (!bufs[name]) {
            bufs[name] = fetch('pack/snd/' + name + '.ogg').then(function (r) {
                if (!r.ok) throw new Error(name + ': ' + r.status);
                return r.arrayBuffer();
            }).then(function (b) {
                return new OfflineAudioContext(1, 1, 22050).decodeAudioData(b);
            }).then(function (a) {
                var d = a.getChannelData(0), peak = 0;
                for (var i = 0; i < d.length; i++) peak = Math.max(peak, Math.abs(d[i]));
                return { buf: a, gain: peak > 0 && peak < 0.946 ? 0.946 / peak : 1 };
            });
            bufs[name].catch(function (e) { console.log('sfx ' + e); });
        }
        return bufs[name];
    }
    return {
        sfx: function (name) {
            if (!ok) return;
            ctx = ctx || new (window.AudioContext || window.webkitAudioContext)();
            load(name).then(function (e) {
                if (voices[name]) try { voices[name].stop(); } catch (x) {}
                var s = ctx.createBufferSource(), g = ctx.createGain();
                s.buffer = e.buf;
                g.gain.value = e.gain;
                s.connect(g);
                g.connect(ctx.destination);
                s.start();
                voices[name] = s;
            }, function () {});
        },
        musicPlay: function (name, loop, ms) {
            if (!ok) return 0;
            this.musicStop();
            var a = new Audio('pack/mus/' + name + '.ogg');
            a.loop = !!loop;
            a.volume = 0.5;
            ended = false;
            blocked = false;
            music = a;
            a.addEventListener('ended', function () { if (music === a) ended = true; });
            a.addEventListener('error', function () { if (music === a) ended = true; });
            if (ms > 0) a.addEventListener('loadedmetadata', function () { a.currentTime = ms / 1000; }, { once: true });
            a.play().catch(function () { if (music === a) blocked = true; });
            return 1;
        },
        musicStop: function () {
            if (music) {
                music.pause();
                music.removeAttribute('src');
                music.load();
            }
            music = null;
            ended = true;
            blocked = false;
        },
        musicPlaying: function () { return ended ? 0 : 1; },
        musicPos: function () { return music && !ended ? Math.floor(music.currentTime * 1000) : 0; }
    };
})();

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
