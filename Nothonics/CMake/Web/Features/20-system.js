// System information: processor count, memory, browser, battery and compute pressure.
nothonicsFeatures.push((env) => {
    const nav = typeof navigator !== 'undefined' ? navigator : {};
    // Battery and pressure arrive asynchronously; report the latest values.
    const battery = { source: 0, percent: -1, charging: 0, seconds: -1 };
    if (typeof nav.getBattery === 'function') {
        nav.getBattery().then((b) => {
            const update = () => {
                battery.source = b.charging || b.level === 1 ? 1 : 2;
                battery.percent = Math.round(b.level * 100);
                battery.charging = b.charging ? 1 : 0;
                const seconds = b.charging ? b.chargingTime : b.dischargingTime;
                battery.seconds = Number.isFinite(seconds) ? Math.round(seconds) : -1;
            };
            update();
            for (const event of ['chargingchange', 'levelchange', 'chargingtimechange', 'dischargingtimechange']) {
                b.addEventListener(event, update);
            }
        }).catch(() => {});
    }
    let pressure = 0;
    if (typeof PressureObserver === 'function') {
        try {
            const states = { nominal: 1, fair: 2, serious: 3, critical: 4 };
            const observer = new PressureObserver((records) => {
                const last = records[records.length - 1];
                if (last) pressure = states[last.state] ?? 0;
            });
            observer.observe('cpu').catch(() => {});
            env.shutdownHooks.push(() => observer.disconnect());
        } catch {}
    }
    const browser = () => {
        const brands = nav.userAgentData?.brands ?? [];
        const named = brands.find((b) => !/not.?a.?brand/i.test(b.brand) && b.brand !== 'Chromium')
            ?? brands.find((b) => b.brand === 'Chromium');
        if (named) return [named.brand, Number.parseInt(named.version, 10) || 0];
        const ua = nav.userAgent ?? '';
        for (const [name, pattern] of [['Firefox', /Firefox\/(\d+)/], ['Edge', /Edg\/(\d+)/], ['Chrome', /Chrome\/(\d+)/],
                                       ['Safari', /Version\/(\d+).*Safari/]]) {
            const match = ua.match(pattern);
            if (match) return [name, Number.parseInt(match[1], 10)];
        }
        return ['Unknown browser', 0];
    };
    return {
        cpuCount: () => nav.hardwareConcurrency ?? 1,
        deviceMemoryMb: () => (nav.deviceMemory ?? 0) * 1024,
        crossOriginIsolated: () => (globalThis.crossOriginIsolated ? 1 : 0),
        browserName(pointer, capacity, versionPointer) {
            const [name, version] = browser();
            new Uint32Array(env.memory.buffer, env.toNumber(versionPointer), 1)[0] = version;
            return env.pointer(env.writeString(`Web (${name} ${version})`, pointer, capacity));
        },
        batteryStatus(pointer) {
            new Int32Array(env.memory.buffer, env.toNumber(pointer), 4).set(
                [battery.source, battery.percent, battery.charging, battery.seconds]);
        },
        pressureState: () => pressure,
    };
});

// Debug output and message boxes.
nothonicsFeatures.push((env) => ({
    debugOutput(pointer, length) {
        console.debug(env.string(pointer, length).replace(/\n$/, ''));
    },
    alert(titlePointer, titleLength, messagePointer, messageLength) {
        const text = `${env.string(titlePointer, titleLength)}\n\n${env.string(messagePointer, messageLength)}`;
        if (typeof globalThis.alert === 'function' && !navigator.webdriver) globalThis.alert(text);
        else console.error(text);
    },
}));

// Stack traces.
nothonicsFeatures.push((env) => ({
    stackTrace(pointer, capacity) {
        const lines = String(new Error().stack ?? '').split('\n').slice(2); // drop "Error" and this function
        return env.pointer(env.writeString(lines.map((line) => line.trim()).join('\n'), pointer, capacity));
    },
}));
