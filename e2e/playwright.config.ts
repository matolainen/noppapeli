import { defineConfig, devices } from '@playwright/test';
import { baseURL, port, serverBinary, webRoot } from './base';

export default defineConfig({
  testDir: './tests',
  timeout: 90_000,
  expect: { timeout: 15_000 },
  fullyParallel: false,
  workers: 1,
  forbidOnly: !!process.env.CI,
  reporter: 'list',
  use: {
    baseURL,
    trace: 'retain-on-failure',
  },
  projects: [{ name: 'chromium', use: { ...devices['Desktop Chrome'] } }],
  webServer: {
    command: `"${serverBinary}" ${port} "${webRoot}"`,
    url: baseURL,
    reuseExistingServer: false,
    timeout: 15_000,
  },
});
