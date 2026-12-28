// What the page belongs to. scripts/embed_resources.py writes the names of a product into the
// page as it goes into its firmware; a page that has not been through it, in `npm run dev` or in
// the tests, is the lamp's.

function given(word: string, otherwise: string): string {
  return word.startsWith("__") ? otherwise : word;
}

export const productTitle = given("__PRODUCT_TITLE__", "MYLAMP");
export const productHost = given("__PRODUCT_HOST__", "mylamp");
