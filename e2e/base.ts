import path from 'node:path';

// Playwright loads this file as CommonJS, so __dirname is the e2e directory.
const here = __dirname;

export const port = 4173;
export const baseURL = `http://127.0.0.1:${port}`;
export const repoRoot = path.resolve(here, '..');
export const serverBinary = path.join(repoRoot, 'build', 'noppapeli_server');
export const webRoot = path.join(repoRoot, 'www');
