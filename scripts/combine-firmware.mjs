import { createHash } from 'node:crypto';
import { readFile, writeFile } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';
import { APP_ADDRESS, MAX_IMAGE_SIZE, SIGNED_HEADER_SIZE } from './sign-firmware.mjs';

const BLOCK = 512;
const PAGE = 256;
const FLASH_BASE = 0x10000000;
const STATE_ADDRESS = 0x1000e000;
const FAMILY = 0xe48bff56; // RP2040

function pageBlock(address, payload) {
    const block = Buffer.alloc(BLOCK);
    block.writeUInt32LE(0x0a324655, 0);
    block.writeUInt32LE(0x9e5d5157, 4);
    block.writeUInt32LE(0x2000, 8);
    block.writeUInt32LE(address, 12);
    block.writeUInt32LE(PAGE, 16);
    block.writeUInt32LE(FAMILY, 28);
    block.fill(0xff, 32, 32 + PAGE);
    payload.copy(block, 32);
    block.writeUInt32LE(0x0ab16f30, 508);
    return block;
}

export function combineFirmware(bootloader, firmware) {
    const image = firmware.subarray(SIGNED_HEADER_SIZE);
    if (image.length < 8 || image.length > MAX_IMAGE_SIZE || firmware.toString('ascii', 0, 4) !== 'BKFW' ||
        firmware[4] !== 1 || firmware.readUInt32LE(12) !== image.length || firmware.readUInt32LE(16) !== APP_ADDRESS ||
        !firmware.subarray(20, 52).equals(createHash('sha256').update(image).digest())) {
        throw new Error('Invalid BKFW v1 app image');
    }
    if (!bootloader.length || bootloader.length % BLOCK) throw new Error('Invalid bootloader UF2 length');
    const blocks = [];
    const addresses = new Set();
    for (let i = 0; i < bootloader.length; i += BLOCK) {
        const block = bootloader.subarray(i, i + BLOCK);
        const address = block.readUInt32LE(12);
        if (block.readUInt32LE(0) !== 0x0a324655 || block.readUInt32LE(4) !== 0x9e5d5157 ||
            block.readUInt32LE(8) !== 0x2000 || block.readUInt32LE(16) !== PAGE ||
            block.readUInt32LE(28) !== FAMILY || block.readUInt32LE(508) !== 0x0ab16f30 ||
            address < FLASH_BASE || address >= STATE_ADDRESS || address % PAGE || addresses.has(address)) {
            throw new Error('Invalid or overlapping RP2040 bootloader UF2 block');
        }
        addresses.add(address);
        blocks.push(block);
    }
    if (!addresses.has(FLASH_BASE)) throw new Error('Bootloader UF2 is missing flash stage 2');
    for (let i = 0; i < image.length; i += PAGE) {
        blocks.push(pageBlock(APP_ADDRESS + i, image.subarray(i, i + PAGE)));
    }
    blocks.push(pageBlock(APP_ADDRESS + MAX_IMAGE_SIZE, firmware.subarray(0, SIGNED_HEADER_SIZE)));
    const combined = Buffer.concat(blocks);
    for (let i = 0; i < blocks.length; i++) {
        combined.writeUInt32LE(i, i * BLOCK + 20);
        combined.writeUInt32LE(blocks.length, i * BLOCK + 24);
    }
    return combined;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    const [bootloader, firmware, output, ...extra] = process.argv.slice(2);
    try {
        if (!bootloader || !firmware || !output?.endsWith('.uf2') || extra.length) {
            throw new Error('Usage: node scripts/combine-firmware.mjs <bkboot.uf2> <app.bkfw> <first-install.uf2>');
        }
        const combined = combineFirmware(await readFile(bootloader), await readFile(firmware));
        await writeFile(output, combined, { flag: 'wx' });
    } catch (error) {
        console.error(error.message);
        process.exitCode = 1;
    }
}
