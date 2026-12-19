// Mount IndexedDB-backed storage for saves before main() runs.
Module.preRun = Module.preRun || [];
Module.preRun.push(function () {
    FS.mkdir('/libsdl');
    FS.mount(IDBFS, {}, '/libsdl');
    addRunDependency('idbfs');
    FS.syncfs(true, function () { removeRunDependency('idbfs'); });
});
