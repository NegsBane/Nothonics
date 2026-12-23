// WebSockets. Each belongs to a WebSocket object of the module until that closes it.
nothonicsFeatures.push((env) => {
    const CONNECTING = 1, OPEN = 2, CLOSED = 0, FAILED = 3;
    const sockets = new Map();
    env.shutdownHooks.push(() => {
        for (const socket of sockets.values()) socket.close();
        sockets.clear();
    });
    return {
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
