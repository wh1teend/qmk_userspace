import { createHash, createPrivateKey, sign } from 'node:crypto';
import { readFile, writeFile } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

export const APP_ADDRESS = 0x10010000;
export const MAX_IMAGE_SIZE = 192 * 1024;
export const SIGNED_HEADER_SIZE = 112 + 64;

const halves = ['any', 'left', 'right'];

export function signFirmware(image, { boardId, half, version, privateKey }) {
    if (typeof boardId !== 'string' || boardId.length < 1 || boardId.length > 60 || /[^A-Za-z0-9._:/-]/.test(boardId)) {
        throw new Error('Board ID must be 1–60 characters from A–Z, a–z, 0–9, ._:/-');
    }
    const halfCode = halves.indexOf(half);
    if (halfCode < 0) throw new Error('Half must be any, left, or right');
    if (!Number.isInteger(version) || version < 1 || version > 0xffffffff) {
        throw new Error('Version must be an integer from 1 to 4294967295');
    }
    if (image.length < 8 || image.length > MAX_IMAGE_SIZE) throw new Error('Image must be 8–196608 bytes');
    if (privateKey?.type !== 'private' || privateKey.asymmetricKeyType !== 'ed25519') {
        throw new Error('Signing requires an Ed25519 private key');
    }

    const manifest = Buffer.alloc(112);
    manifest.write('BKFW');
    manifest[4] = 1;
    manifest[5] = halfCode;
    manifest[6] = boardId.length;
    manifest.writeUInt32LE(version, 8);
    manifest.writeUInt32LE(image.length, 12);
    manifest.writeUInt32LE(APP_ADDRESS, 16);
    createHash('sha256').update(image).digest().copy(manifest, 20);
    manifest.write(boardId, 52, 'ascii');
    return Buffer.concat([manifest, sign(null, manifest, privateKey), image]);
}

async function main() {
    const [input, output, boardId, half, versionArg, ...extra] = process.argv.slice(2);
    if (!input || !output?.endsWith('.bkfw') || !boardId || !half || !versionArg || /[^0-9]/.test(versionArg) || extra.length) {
        throw new Error('Usage: node scripts/sign-firmware.mjs <input.bin> <output.bkfw> <board-id> <any|left|right> <version>');
    }
    const pem = process.env.BKBOOT_SIGNING_KEY;
    let privateKey;
    try {
        if (!pem?.trimStart().startsWith('-----BEGIN PRIVATE KEY-----')) throw new Error();
        privateKey = createPrivateKey(pem);
    } catch {
        throw new Error('BKBOOT_SIGNING_KEY must contain an Ed25519 PKCS#8 PEM private key');
    }
    const image = await readFile(input);
    const firmware = signFirmware(image, { boardId, half, version: Number(versionArg), privateKey });
    await writeFile(output, firmware, { flag: 'wx' });
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    main().catch(error => {
        console.error(error.message);
        process.exitCode = 1;
    });
}
