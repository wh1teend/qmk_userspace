import { execFileSync } from 'node:child_process';
import { generateKeyPairSync } from 'node:crypto';
import { mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { combineFirmware } from './combine-firmware.mjs';
import { signFirmware } from './sign-firmware.mjs';

async function main() {
    const [bkboot, sdk, ...extra] = process.argv.slice(2);
    if (!bkboot || !sdk || extra.length) {
        throw new Error('Usage: node scripts/build-dev-artifacts.mjs <bkboot-repo> <pico-sdk-1.5.1>');
    }
    const userspace = fileURLToPath(new URL('..', import.meta.url));
    const { privateKey, publicKey } = generateKeyPairSync('ed25519');
    const publicHex = Buffer.from(publicKey.export({ format: 'jwk' }).x, 'base64url').toString('hex');
    const env = { ...process.env };
    delete env.BKBOOT_SIGNING_KEY;
    const cmake = (...args) => execFileSync('cmake', args, { env, stdio: 'inherit' });
    const root = join(userspace, 'dist-dev');
    await mkdir(root, { recursive: true });
    const output = await mkdtemp(join(root, 'DEV-'));
    const build = await mkdtemp(join(tmpdir(), 'bkboot-build-'));
    try {
        for (const size of ['3x6', '3x5']) {
            // The board, not the keymap: any keymap built for it installs through the same bkboot.
            const boardId = `bastardkb/charybdis/${size}/splinktegrated_rev1`;
            const target = `${boardId.replaceAll('/', '_')}_ec11`;
            const image = await readFile(join(userspace, '.build', `${target}.bin`));
            const firmware = signFirmware(image, { boardId, half: 'any', version: 1, privateKey });
            // Same key, newer version: sent to one half after first-install, split clone carries it to the other.
            const update = signFirmware(image, { boardId, half: 'any', version: 2, privateKey });
            const profile = join(build, size);
            cmake('-S', resolve(bkboot), '-B', profile, `-DPICO_SDK_PATH=${resolve(sdk)}`,
                `-DBKBOOT_BOARD_ID=${boardId}`, '-DBKBOOT_HALF=0', '-DBKBOOT_APP_REGION_END=0x101C0000',
                `-DBKBOOT_PUBLIC_KEY_HEX=${publicHex}`);
            cmake('--build', profile, '--parallel');
            const bootloader = await readFile(join(profile, 'bkboot.uf2'));
            const stem = join(output, `DEV-${target}`);
            await writeFile(`${stem}-bkboot.uf2`, bootloader);
            await writeFile(`${stem}.bkfw`, firmware);
            await writeFile(`${stem}-v2.bkfw`, update);
            await writeFile(`${stem}-first-install.uf2`, combineFirmware(bootloader, firmware));
            // A ROM escape app built into .build-escape (BKBOOT_ROM_ESCAPE=yes) gets the same key,
            // so this DEV bkboot can be left again without a BOOT button.
            const escape = await readFile(join(userspace, '.build-escape', `${target}.bin`)).catch(() => null);
            if (escape) {
                await writeFile(`${stem}-escape-v3.bkfw`, signFirmware(escape, { boardId, half: 'any', version: 3, privateKey }));
            }
        }
        await writeFile(join(output, 'DEV-public-key.hex'), `${publicHex}\n`);
        console.log(`DEV artifacts (never distribute): ${output}`);
    } catch (error) {
        await rm(output, { recursive: true, force: true });
        throw error;
    } finally {
        await rm(build, { recursive: true, force: true });
    }
}

main().catch(error => {
    console.error(error.message);
    process.exitCode = 1;
});
