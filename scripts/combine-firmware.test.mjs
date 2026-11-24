import assert from 'node:assert/strict';
import { generateKeyPairSync } from 'node:crypto';
import { test } from 'node:test';
import { combineFirmware } from './combine-firmware.mjs';
import { signFirmware } from './sign-firmware.mjs';

const boot = Buffer.alloc(512);
for (const [offset, value] of [[0, 0x0a324655], [4, 0x9e5d5157], [8, 0x2000], [12, 0x10000000],
    [16, 256], [24, 1], [28, 0xe48bff56], [508, 0x0ab16f30]]) boot.writeUInt32LE(value, offset);
boot.fill(0xbc, 32, 288);
const { privateKey } = generateKeyPairSync('ed25519');
const image = Buffer.alloc(300, 0xab);
const firmware = signFirmware(image, { boardId: 'test', half: 'any', version: 1, privateKey });

test('combines contiguous numbered UF2 blocks without touching the bootloader journal sectors', () => {
    const output = combineFirmware(boot, firmware);
    assert.equal(output.length, 4 * 512);
    for (const [i, address] of [0x10000000, 0x10010000, 0x10010100, 0x10040000].entries()) {
        const offset = i * 512;
        assert.equal(output.readUInt32LE(offset + 12), address);
        assert.equal(output.readUInt32LE(offset + 16), 256);
        assert.equal(output.readUInt32LE(offset + 20), i);
        assert.equal(output.readUInt32LE(offset + 24), 4);
        assert.equal(output.readUInt32LE(offset + 28), 0xe48bff56);
    }
    assert.deepEqual(output.subarray(32, 288), boot.subarray(32, 288));
    assert.deepEqual(output.subarray(512 + 32, 512 + 288), image.subarray(0, 256));
    assert.deepEqual(output.subarray(1024 + 32, 1024 + 76), image.subarray(256));
    assert.deepEqual(output.subarray(1024 + 76, 1024 + 288), Buffer.alloc(212, 0xff));
    assert.deepEqual(output.subarray(1536 + 32, 1536 + 208), firmware.subarray(0, 176));
    assert.deepEqual(output.subarray(1536 + 208, 1536 + 288), Buffer.alloc(80, 0xff));
});

test('rejects malformed packages, duplicate or out-of-range boot blocks', () => {
    assert.throws(() => combineFirmware(boot.subarray(0, 511), firmware), /UF2 length/);
    assert.throws(() => combineFirmware(Buffer.concat([boot, boot]), firmware), /overlapping/);
    const outside = Buffer.from(boot);
    for (const address of [0x1000e000, 0x1000f000]) {
        outside.writeUInt32LE(address, 12);
        assert.throws(() => combineFirmware(outside, firmware), /overlapping/);
    }
    const invalid = Buffer.from(firmware);
    invalid[176] ^= 1;
    assert.throws(() => combineFirmware(boot, invalid), /Invalid BKFW/);
});
