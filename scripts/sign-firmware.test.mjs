import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash, generateKeyPairSync, verify } from 'node:crypto';
import { mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { signFirmware } from './sign-firmware.mjs';

const { privateKey, publicKey } = generateKeyPairSync('ed25519');
const boardId = 'bastardkb/charybdis/3x6/splinktegrated_rev1:ec11';
const image = Buffer.from('0010042009000110aabbccdd', 'hex');
const opts = { boardId, half: 'right', version: 0x12345678, privateKey };

function checkSignedPackage(firmware) {
    assert.equal(firmware.length, 176 + image.length);
    const manifest = firmware.subarray(0, 112);
    const signature = firmware.subarray(112, 176);
    assert.deepEqual(manifest.subarray(0, 20), Buffer.from(`424b46570102${boardId.length.toString(16)}00785634120c00000000000110`, 'hex'));
    assert.deepEqual(manifest.subarray(20, 52), createHash('sha256').update(image).digest());
    assert.deepEqual(manifest.subarray(52), Buffer.from(boardId.padEnd(60, '\0')));
    assert.deepEqual(firmware.subarray(176), image);
    assert.ok(verify(null, manifest, publicKey, signature));
    manifest[8] ^= 1;
    assert.equal(verify(null, manifest, publicKey, signature), false);
}

test('signs the exact v1 manifest followed by its signature and unmodified image', () => {
    checkSignedPackage(signFirmware(image, opts));
});

test('enforces canonical board IDs, halves, versions, image size, and key type', () => {
    for (const bad of ['', 'a'.repeat(61), 'ec11\n', 'кb', 'ec11 test']) {
        assert.throws(() => signFirmware(image, { ...opts, boardId: bad }), /Board ID/);
    }
    for (const bad of [0, -1, 0x100000000, 1.5, '1']) {
        assert.throws(() => signFirmware(image, { ...opts, version: bad }), /Version/);
    }
    assert.throws(() => signFirmware(image, { ...opts, half: 'both' }), /Half/);
    assert.throws(() => signFirmware(image, { ...opts, privateKey: publicKey }), /private key/);
    const wrongKey = generateKeyPairSync('x25519').privateKey;
    assert.throws(() => signFirmware(image, { ...opts, privateKey: wrongKey }), /private key/);
    for (const length of [7, 196609]) assert.throws(() => signFirmware(Buffer.alloc(length), opts), /Image/);
    for (const length of [8, 196608]) assert.equal(signFirmware(Buffer.alloc(length), opts).length, 176 + length);
    for (const [index, half] of ['any', 'left', 'right'].entries()) {
        assert.equal(signFirmware(image, { ...opts, half })[5], index);
    }
});

test('CLI reads a PEM from the environment and never overwrites a package', async () => {
    const dir = await mkdtemp(join(tmpdir(), 'bkfw-test-'));
    try {
        const input = join(dir, 'app.bin');
        const output = join(dir, 'app.bkfw');
        await writeFile(input, image);
        const args = [fileURLToPath(new URL('./sign-firmware.mjs', import.meta.url)), input, output, boardId, opts.half, String(opts.version)];
        const run = key => spawnSync(process.execPath, args, {
            encoding: 'utf8', env: { ...process.env, BKBOOT_SIGNING_KEY: key },
        });
        assert.match(run('').stderr, /BKBOOT_SIGNING_KEY/);
        const pem = privateKey.export({ type: 'pkcs8', format: 'pem' });
        const result = run(pem);
        assert.equal(result.status, 0, result.stderr);
        checkSignedPackage(await readFile(output));
        const repeat = run(pem);
        assert.equal(repeat.status, 1);
        assert.match(repeat.stderr, /EEXIST/);
    } finally {
        await rm(dir, { recursive: true, force: true });
    }
});
