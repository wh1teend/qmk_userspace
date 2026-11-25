import { createHash, createPrivateKey, sign } from 'node:crypto';
import { readFile, writeFile } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

import {
    BKBOOT_BOARD_BYTES, BKBOOT_LOAD_ADDRESS as APP_ADDRESS, BKBOOT_MAX_IMAGE as MAX_IMAGE_SIZE, BKBOOT_MIN_IMAGE,
    BKFW_BOARD_LENGTH_OFFSET, BKFW_BOARD_OFFSET, BKFW_DIGEST_OFFSET, BKFW_FORMAT, BKFW_FORMAT_OFFSET, BKFW_HALF_OFFSET,
    BKFW_HALVES, BKFW_HEADER_BYTES as SIGNED_HEADER_SIZE, BKFW_IMAGE_SIZE_OFFSET, BKFW_LOAD_ADDRESS_OFFSET, BKFW_MAGIC,
    BKFW_MANIFEST_BYTES, BKFW_VERSION_OFFSET,
} from './protocol.generated.mjs';

export { APP_ADDRESS, MAX_IMAGE_SIZE, SIGNED_HEADER_SIZE };

export function signFirmware(image, { boardId, half, version, privateKey }) {
    if (typeof boardId !== 'string' || boardId.length < 1 || boardId.length > BKBOOT_BOARD_BYTES || /[^A-Za-z0-9._:/-]/.test(boardId)) {
        throw new Error('Board ID must be 1–60 characters from A–Z, a–z, 0–9, ._:/-');
    }
    const halfCode = BKFW_HALVES.indexOf(half);
    if (halfCode < 0) throw new Error('Half must be any, left, or right');
    if (!Number.isInteger(version) || version < 1 || version > 0xffffffff) {
        throw new Error('Version must be an integer from 1 to 4294967295');
    }
    if (image.length < BKBOOT_MIN_IMAGE || image.length > MAX_IMAGE_SIZE) throw new Error('Image must be 8–196608 bytes');
    if (privateKey?.type !== 'private' || privateKey.asymmetricKeyType !== 'ed25519') {
        throw new Error('Signing requires an Ed25519 private key');
    }

    const manifest = Buffer.alloc(BKFW_MANIFEST_BYTES);
    manifest.write(BKFW_MAGIC);
    manifest[BKFW_FORMAT_OFFSET] = BKFW_FORMAT;
    manifest[BKFW_HALF_OFFSET] = halfCode;
    manifest[BKFW_BOARD_LENGTH_OFFSET] = boardId.length;
    manifest.writeUInt32LE(version, BKFW_VERSION_OFFSET);
    manifest.writeUInt32LE(image.length, BKFW_IMAGE_SIZE_OFFSET);
    manifest.writeUInt32LE(APP_ADDRESS, BKFW_LOAD_ADDRESS_OFFSET);
    createHash('sha256').update(image).digest().copy(manifest, BKFW_DIGEST_OFFSET);
    manifest.write(boardId, BKFW_BOARD_OFFSET, 'ascii');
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
