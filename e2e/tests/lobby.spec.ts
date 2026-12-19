import { expect, test } from '@playwright/test';
import { heardSince, openLobby, relax, submit } from './helpers';

test.beforeEach(async ({ page }) => {
  await openLobby(page);
});

test('shows the lobby and hides the table', async ({ page }) => {
  await expect(page).toHaveTitle('Noppapeli');
  await expect(page.getByRole('heading', { name: 'Noppapeli' })).toBeVisible();
  await expect(page.getByRole('heading', { name: 'Against the computer' })).toBeVisible();
  await expect(page.getByRole('heading', { name: 'With other players' })).toBeVisible();
  await expect(page.locator('#solo-form button')).toHaveText('Play');
  await expect(page.locator('#create-form button')).toHaveText('Create room');
  await expect(page.locator('#join-form button')).toHaveText('Join room');
  await expect(page.locator('#waiting')).toBeHidden();
  await expect(page.locator('#table')).toBeHidden();
  await expect(page.locator('#solo-dice')).toHaveValue('5');
  await expect(page.locator('#players')).toHaveValue('2');
});

test('keeps the lobby when a required field is empty', async ({ page }) => {
  await page.locator('#solo-form button').click();
  await expect(page.locator('#lobby')).toBeVisible();
  await expect(page.locator('#table')).toBeHidden();
  expect(await page.locator('#solo-name').evaluate((input) => (input as HTMLInputElement).validity.valueMissing)).toBe(true);

  await page.locator('#create-form button').click();
  await expect(page.locator('#waiting')).toBeHidden();
  expect(await page.locator('#create-name').evaluate((input) => (input as HTMLInputElement).validity.valueMissing)).toBe(true);

  await page.locator('#join-name').fill('Ada');
  await page.locator('#join-form button').click();
  await expect(page.locator('#waiting')).toBeHidden();
  expect(await page.locator('#join-code').evaluate((input) => (input as HTMLInputElement).validity.valueMissing)).toBe(true);
});

test('blocks dice, round, and player counts outside the form limits', async ({ page }) => {
  await page.locator('#solo-name').fill('Ada');
  await page.locator('#solo-dice').fill('4');
  await page.locator('#solo-form button').click();
  expect(await page.locator('#solo-dice').evaluate((input) => (input as HTMLInputElement).validity.rangeUnderflow)).toBe(true);
  await expect(page.locator('#table')).toBeHidden();

  await page.locator('#solo-dice').fill('5');
  await page.locator('#solo-rounds').fill('1001');
  await page.locator('#solo-form button').click();
  expect(await page.locator('#solo-rounds').evaluate((input) => (input as HTMLInputElement).validity.rangeOverflow)).toBe(true);

  await page.locator('#create-name').fill('Ada');
  await page.locator('#players').fill('1');
  await page.locator('#create-form button').click();
  expect(await page.locator('#players').evaluate((input) => (input as HTMLInputElement).validity.rangeUnderflow)).toBe(true);
  await expect(page.locator('#waiting')).toBeHidden();
});

test('shows the server reason for a blank name or an out-of-range setup', async ({ page }) => {
  await relax(page, '#solo-name', '   ');
  await submit(page, '#solo-form');
  await expect(page.locator('#lobby-error')).toHaveText('Enter a name.');

  await relax(page, '#solo-name', 'Ada');
  await relax(page, '#solo-dice', '3');
  await submit(page, '#solo-form');
  await expect(page.locator('#lobby-error')).toHaveText('Enter a whole number of dice from 5 to 10.');

  await relax(page, '#solo-dice', '5');
  await relax(page, '#solo-rounds', '0');
  await submit(page, '#solo-form');
  await expect(page.locator('#lobby-error')).toHaveText('Enter a whole number of rounds from 1 to 1000.');

  await relax(page, '#create-name', 'Ada');
  await relax(page, '#players', '21');
  await relax(page, '#dice-count', '5');
  await relax(page, '#rounds', '1');
  await submit(page, '#create-form');
  await expect(page.locator('#lobby-error')).toHaveText('Enter a whole number of players from 2 to 20.');
});

test('refuses a room code that does not exist', async ({ page }) => {
  await page.locator('#join-name').fill('Ada');
  await page.locator('#join-code').fill('nope');
  await page.locator('#join-form button').click();
  await expect(page.locator('#lobby-error')).toHaveText('No room with that code.');
  await expect(page.locator('#waiting')).toBeHidden();
});

test('says the page is not connected when the socket is already closed', async ({ page }) => {
  await page.evaluate(() => {
    (window as unknown as { __npSocket: WebSocket }).__npSocket.close();
  });
  await expect(page.locator('#lobby-error')).toHaveText('The connection closed. Reload the page to rejoin.');

  await page.locator('#solo-name').fill('Ada');
  await page.locator('#solo-form button').click();
  await expect(page.locator('#lobby-error')).toHaveText('Not connected yet.');
  await expect(page.locator('#table')).toBeHidden();
});

test('forgets a seat token the server does not recognize', async ({ page }) => {
  await page.evaluate(() => {
    sessionStorage.setItem('np-code', 'ABCD');
    sessionStorage.setItem('np-token', 'not-a-seat');
  });
  await page.reload();
  await expect(page.locator('#lobby-error')).toHaveText('That seat is not in the room.');
  await expect(page.locator('#lobby')).toBeVisible();
  await expect.poll(() => page.evaluate(() => sessionStorage.getItem('np-token'))).toBeNull();
  await heardSince(page, 0, (message) => message.ok === false && message.error === 'That seat is not in the room.');
});
