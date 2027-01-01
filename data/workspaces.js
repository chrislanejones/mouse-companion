// Put after zones.js in the scripts that save and open workspaces.

function isAppWindow(window) {
    return window.normalWindow && !window.transient && !window.skipTaskbar && window.resourceClass != "mouse-companion";
}

function isHere(window) {
    const desktops = Array.from(window.desktops);
    return desktops.length === 0 || desktops.some(d => d.id === workspace.currentDesktop.id);
}

function maximizeArea(screen) {
    return workspace.clientArea(KWin.MaximizeArea, screen, workspace.currentDesktop);
}

function fills(frame, area) {
    return ["x", "y", "width", "height"].every(side => Math.abs(frame[side] - area[side]) < 2);
}

// The windows on this desktop, bottom to top. Places are parts of the screen, so
// they still make sense if the screen's size changes.
function captureWorkspace(name) {
    const windows = Array.from(workspace.stackingOrder).filter(w => isAppWindow(w) && isHere(w)).map(w => {
        const screen = w.output.geometry;
        const frame = w.frameGeometry;
        const zones = zonesOn(w.output);
        return {
            app: String(w.desktopFileName), class: String(w.resourceClass), title: String(w.caption),
            output: w.output.name,
            x: (frame.x - screen.x) / screen.width, y: (frame.y - screen.y) / screen.height,
            width: frame.width / screen.width, height: frame.height / screen.height,
            zone: zones.length > 1 ? zones.indexOf(w.tile) : -1,
            maximized: fills(frame, maximizeArea(w.output)),
            minimized: w.minimized
        };
    });
    tellApp("WorkspaceCaptured", name, JSON.stringify(windows));
}

function outputFor(wanted) {
    return Array.from(workspace.screens).find(s => s.name === wanted.output) || workspace.activeScreen;
}

function frameFor(wanted) {
    const output = outputFor(wanted);
    if (wanted.maximized) return maximizeArea(output);
    const screen = output.geometry;
    return {
        x: Math.round(screen.x + wanted.x * screen.width), y: Math.round(screen.y + wanted.y * screen.height),
        width: Math.round(wanted.width * screen.width), height: Math.round(wanted.height * screen.height)
    };
}

function place(window, wanted) {
    const output = outputFor(wanted);
    window.minimized = false;
    window.fullScreen = false;
    if (!isHere(window)) window.desktops = [workspace.currentDesktop];
    window.setMaximize(false, false);
    window.tile = null;
    if (window.output.name !== output.name) workspace.sendClientToScreen(window, output);
    const zone = wanted.zone >= 0 ? zonesOn(output)[wanted.zone] : undefined;
    if (zone) {
        window.tile = zone;
    } else if (wanted.maximized) {
        window.setMaximize(true, true);
    } else {
        window.frameGeometry = frameFor(wanted);
    }
    if (wanted.minimized) window.minimized = true;
}

// Moves windows that are open already, then waits for the app to start the rest.
function openWorkspace(...wanted) {
    const found = wanted.map(() => null);
    const same = (window, w) => (w.app && window.desktopFileName == w.app) || window.resourceClass == w.class;
    const give = (window, i) => {
        found[i] = window;
        place(window, wanted[i]);
    };

    const open = Array.from(workspace.stackingOrder).filter(isAppWindow);
    open.sort((a, b) => isHere(b) - isHere(a));
    for (const fits of [(window, w) => same(window, w) && window.caption == w.title, same]) {
        for (const window of open) {
            if (found.includes(window)) continue;
            const i = wanted.findIndex((w, n) => !found[n] && fits(window, w));
            if (i >= 0) give(window, i);
        }
    }
    const stack = () => {
        const shown = found.filter(w => w && !w.deleted && !w.minimized);
        shown.forEach(w => workspace.raiseWindow(w));
        if (shown.length) workspace.activeWindow = shown[shown.length - 1];
    };
    stack();

    // Once new windows are quiet: some apps resize themselves, and each comes up on top.
    let fresh = [];
    const settle = new QTimer();
    settle.singleShot = true;
    settle.interval = 400;
    settle.timeout.connect(() => {
        for (const i of fresh) {
            if (found[i].deleted) continue;
            if (wanted[i].zone < 0 && !fills(found[i].frameGeometry, frameFor(wanted[i]))) place(found[i], wanted[i]);
        }
        stack();
        tellApp("WorkspaceFilled", fresh.join(" "), false);
        fresh = [];
    });

    workspace.windowAdded.connect(window => {
        if (!isAppWindow(window)) return;
        const i = wanted.findIndex((w, n) => !found[n] && same(window, w));
        if (i < 0) return;
        give(window, i);
        fresh.push(i);
        settle.start();
    });
    tellApp("WorkspaceFilled", found.map((w, i) => w ? i : "").join(" "), true);
}
