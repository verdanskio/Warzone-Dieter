export function verifyMemory(exports) {
  const base = 0x1000000000n;
  const cases = [[base, 8, 0n], [base + 56n, 8, 56n], [base + 57n, 8, -1n],
    [base - 1n, 1, -1n], [base + 0x100000000n, 4, -1n], [base, 0, -1n]];
  for (const [address, width, expected] of cases) {
    if (exports.guest_offset(address, base, 64, width) !== expected) {
      throw new Error('Controle van het gastgeheugen mislukt');
    }
  }
}
