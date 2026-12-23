// WebSockets, and links for packets that may be lost. Each belongs to an object of the module until that closes it.
nothonicsFeatures.push((env) => {
    const CONNECTING = 1, OPEN = 2, CLOSED = 0, FAILED = 3;
    const sockets = new Map();
    env.shutdownHooks.push(() => {
        for (const socket of sockets.values()) socket.close();
        sockets.clear();
    });
    // Where to say what happens to one of them
    const reporter = (token, key, socket) => {
        const mine = (action) => {
            if (sockets.get(key) === socket) env.call(action);
        };
        return {
            state: (state) => mine(() => env.exports.nt_socket_state(token, state)),
            message: (bytes) => mine(() => {
                const pointer = env.toNumber(env.exports.nt_socket_message(token, env.pointer(bytes.length)));
                if (bytes.length && pointer) new Uint8Array(env.memory.buffer, pointer, bytes.length).set(bytes);
            }),
            end(state) {
                this.state(state);
                if (sockets.get(key) === socket) sockets.delete(key);
            },
        };
    };
    // These two look like a WebSocket to socketSend and socketClose.
    const openTransport = (url, socket, report) => {
        const [address, hash] = url.split('#');
        const options = { congestionControl: 'low-latency', requireUnreliable: true };
        if (hash) options.serverCertificateHashes = [{ algorithm: 'sha-256', value: Uint8Array.from(hash.match(/../g) ?? [], (digits) => parseInt(digits, 16)) }];
        const transport = new WebTransport(address, options);
        let writer;
        socket.close = () => transport.close();
        socket.send = (bytes) => void writer.write(bytes).catch(() => {});
        transport.ready.then(async () => {
            writer = (transport.datagrams.createWritable?.() ?? transport.datagrams.writable).getWriter();
            socket.readyState = WebSocket.OPEN;
            report.state(OPEN);
            for (const reader = transport.datagrams.readable.getReader(); ;) {
                const { value, done } = await reader.read();
                if (done) break;
                report.message(value);
            }
        }).catch(() => {});
        transport.closed.then(() => report.end(CLOSED), () => report.end(socket.readyState === WebSocket.OPEN ? CLOSED : FAILED));
    };
    const openPeer = (url, socket, report) => {
        const signal = new WebSocket(url);
        const peer = new RTCPeerConnection();
        const channel = peer.createDataChannel('nothonics', { negotiated: true, id: 0, ordered: false, maxRetransmits: 0 });
        channel.binaryType = 'arraybuffer';
        const end = () => {
            const opened = socket.readyState === WebSocket.OPEN;
            socket.readyState = WebSocket.CLOSED;
            signal.close();
            peer.close();
            report.end(opened ? CLOSED : FAILED);
        };
        socket.close = end;
        socket.send = (bytes) => channel.send(bytes);
        signal.onopen = () => peer.setLocalDescription().then(() => signal.send(peer.localDescription.sdp)).catch(end);
        signal.onmessage = ({ data }) => {
            const sdp = typeof data === 'string' ? data : new TextDecoder().decode(data);
            peer.setRemoteDescription({ type: 'answer', sdp }).catch(end);
        };
        signal.binaryType = 'arraybuffer';
        signal.onerror = signal.onclose = () => {
            if (!peer.remoteDescription) end(); // it is not needed after the answer
        };
        channel.onopen = () => {
            socket.readyState = WebSocket.OPEN;
            signal.close();
            report.state(OPEN);
        };
        channel.onmessage = ({ data }) => report.message(new Uint8Array(data));
        channel.onclose = end;
        peer.onconnectionstatechange = () => {
            if (peer.connectionState === 'failed' || peer.connectionState === 'closed') end();
        };
    };
    return {
        linkSupported(kind) {
            return (kind === 0 ? typeof WebTransport : typeof RTCPeerConnection) === 'function' ? 1 : 0;
        },
        linkOpen(token, kind, urlPointer, urlLength) {
            const key = env.toNumber(token);
            const socket = { readyState: WebSocket.CONNECTING, bufferedAmount: 0, close() {}, send() {} };
            sockets.set(key, socket);
            try {
                (kind === 0 ? openTransport : openPeer)(env.string(urlPointer, urlLength), socket, reporter(token, key, socket));
            } catch {
                sockets.delete(key);
                return FAILED;
            }
            return CONNECTING;
        },
        socketOpen(token, urlPointer, urlLength, protocolPointer, protocolLength) {
            const key = env.toNumber(token);
            const protocol = env.string(protocolPointer, protocolLength);
            let socket;
            try {
                socket = protocol ? new WebSocket(env.string(urlPointer, urlLength), protocol) : new WebSocket(env.string(urlPointer, urlLength));
            } catch {
                return FAILED;
            }
            socket.binaryType = 'arraybuffer';
            sockets.set(key, socket);
            const mine = (action) => {
                if (sockets.get(key) === socket) env.call(action);
            };
            let opened = false;
            socket.onopen = () => {
                opened = true;
                mine(() => env.exports.nt_socket_state(token, OPEN));
            };
            socket.onmessage = ({ data }) => mine(() => {
                const bytes = typeof data === 'string' ? nothonicsEncoder.encode(data) : new Uint8Array(data);
                const pointer = env.toNumber(env.exports.nt_socket_message(token, env.pointer(bytes.length)));
                if (bytes.length && pointer) new Uint8Array(env.memory.buffer, pointer, bytes.length).set(bytes);
            });
            socket.onclose = () => {
                mine(() => env.exports.nt_socket_state(token, opened ? CLOSED : FAILED));
                if (sockets.get(key) === socket) sockets.delete(key);
            };
            return CONNECTING;
        },
        socketSend(token, pointer, length) {
            const socket = sockets.get(env.toNumber(token));
            if (!socket || socket.readyState !== WebSocket.OPEN) return 0;
            const size = env.toNumber(length);
            socket.send(size ? env.bytes(pointer, size).slice() : new Uint8Array(0));
            return 1;
        },
        socketQueued(token) {
            return Math.min(sockets.get(env.toNumber(token))?.bufferedAmount ?? 0, 0x7fffffff);
        },
        socketClose(token) {
            const key = env.toNumber(token);
            const socket = sockets.get(key);
            sockets.delete(key);
            socket?.close();
        },
    };
});
