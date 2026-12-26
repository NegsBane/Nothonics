"""Makes the files of People smaller: directions, colors and weights as bytes (KHR_mesh_quantization), which the engine reads as they are.
PeopleKit calls it for each file. By hand: python PeoplePack.py folder, for all files in it that are not small yet."""
import sys, os, json, struct
import numpy as np
SIZE = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}; WIDE = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}

def pack(path):
    b = open(path, 'rb').read(); n = struct.unpack_from('<I', b, 12)[0]; j = json.loads(b[20:20 + n]); raw = b[28 + n:]
    if 'KHR_mesh_quantization' in j.get('extensionsUsed', []): return False
    def read(a):
        v = j['bufferViews'][a['bufferView']]; t = SIZE[a['componentType']]; w = WIDE[a['type']]; s = v.get('byteStride') or w * t().nbytes; o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        i = np.arange(a['count'])[:, None] * s + np.arange(w * t().nbytes) + o; A = np.frombuffer(raw, np.uint8)[i].copy().view(t).reshape(-1, w); return A.astype(float) / np.iinfo(t).max if a.get('normalized') else A
    use = {}
    for m in j['meshes']:
        for p in m['primitives']:
            for k, i in p['attributes'].items(): use[i] = k
            use[p['indices']] = 'index'
    out = bytearray(); views = []
    for i, a in enumerate(j['accessors']):
        A = read(a); k = use.get(i, ''); a.pop('byteOffset', None); stride = None
        if k == 'NORMAL': A = np.concatenate([np.round(np.clip(A / np.maximum(np.linalg.norm(A, axis=1, keepdims=True), 1e-9), -1, 1) * 127).astype(np.int8), np.zeros((len(A), 1), np.int8)], 1); a.update(componentType=5120, normalized=True); stride = 4; a.pop('min', 0); a.pop('max', 0)
        elif k == 'COLOR_0': A = np.round(np.clip(A, 0, 1) * 255).astype(np.uint8); A = A if A.shape[1] == 4 else np.concatenate([A, np.full((len(A), 1), 255, np.uint8)], 1); a.update(componentType=5121, normalized=True, type='VEC4'); a.pop('min', 0); a.pop('max', 0)
        elif k == 'WEIGHTS_0':
            A = A / np.maximum(A.sum(1, keepdims=True), 1e-9); q = np.round(A * 255).astype(int); q[np.arange(len(q)), A.argmax(1)] += 255 - q.sum(1); A = q.astype(np.uint8); a.update(componentType=5121, normalized=True)
        elif k == 'JOINTS_0': A = A.astype(np.uint8); a['componentType'] = 5121
        out += b'\0' * (-len(out) % 4); v = {'buffer': 0, 'byteOffset': len(out), 'byteLength': A.nbytes}
        if stride: v['byteStride'] = stride
        if k: v['target'] = 34963 if k == 'index' else 34962
        out += A.tobytes(); a['bufferView'] = len(views); views.append(v)
    out += b'\0' * (-len(out) % 4); j['bufferViews'] = views; j['buffers'] = [{'byteLength': len(out)}]
    for k in ('extensionsUsed', 'extensionsRequired'): j[k] = sorted({*j.get(k, []), 'KHR_mesh_quantization'})
    t = json.dumps(j, separators=(',', ':')).encode(); t += b' ' * (-len(t) % 4)
    with open(path, 'wb') as f: f.write(struct.pack('<III', 0x46546C67, 2, 28 + len(t) + len(out)) + struct.pack('<II', len(t), 0x4E4F534A) + t + struct.pack('<II', len(out), 0x004E4942) + out)
    return True
if __name__ == '__main__': print(sum(pack(os.path.join(sys.argv[1], f)) for f in sorted(os.listdir(sys.argv[1])) if f.endswith('.glb')), 'files made smaller')
