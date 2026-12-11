const root = document.documentElement;
const themeButton = document.querySelector(".theme-toggle");
const systemTheme = matchMedia("(prefers-color-scheme: dark)");
const activeTheme = () => root.dataset.theme || (systemTheme.matches ? "dark" : "light");

function updateThemeButton() {
  const next = activeTheme() === "dark" ? "light" : "dark";
  themeButton.textContent = next === "dark" ? "Dark mode" : "Light mode";
  themeButton.setAttribute("aria-label", `Switch to ${next} mode`);
}

themeButton.hidden = false;
updateThemeButton();
systemTheme.addEventListener("change", updateThemeButton);
themeButton.addEventListener("click", () => {
  const theme = activeTheme() === "dark" ? "light" : "dark";
  root.dataset.theme = theme;
  updateThemeButton();
  try {
    localStorage.setItem("hum-theme", theme);
  } catch {
    // The current page still uses the selected theme.
  }
});

const sidebar = document.querySelector(".sidebar-menu");
const mobile = matchMedia("(max-width: 56rem)");
function updateSidebar() {
  sidebar.open = !mobile.matches;
}
updateSidebar();
mobile.addEventListener("change", updateSidebar);

const searchButton = document.querySelector(".search-trigger");
const dialog = document.querySelector(".search-dialog");
const input = document.querySelector("#hum-search");
const status = document.querySelector(".search-status");
const results = document.querySelector(".search-results");
const indexUrl = new URL(searchButton.dataset.index, document.baseURI);
const siteUrl = new URL("../", indexUrl);
let searchIndex;

function loadSearchIndex() {
  searchIndex ??= fetch(indexUrl)
    .then((response) => {
      if (!response.ok) throw new Error(`Search index returned ${response.status}`);
      return response.json();
    })
    .then(({ docs }) => docs.map((entry) => ({
      ...entry,
      normalizedTitle: entry.title.toLowerCase(),
      normalizedText: entry.text.toLowerCase(),
    })))
    .catch((error) => {
      searchIndex = undefined;
      throw error;
    });
  return searchIndex;
}

async function search() {
  const value = input.value;
  const query = value.trim().toLowerCase();
  results.replaceChildren();
  if (query.length < 2) {
    status.textContent = "Enter at least two characters.";
    return;
  }
  status.textContent = "Searching…";
  try {
    const index = await loadSearchIndex();
    if (input.value !== value) return;
    const terms = query.split(/\s+/);
    const matches = [];
    for (const entry of index) {
      const { normalizedTitle: title, normalizedText: text } = entry;
      if (!terms.every((term) => title.includes(term) || text.includes(term))) continue;
      const symbol = title.split("::").at(-1);
      let score = 0;
      if (title === query) score = 4;
      else if (symbol === query) score = 3;
      else if (title.startsWith(query) || symbol.startsWith(query)) score = 2;
      else if (title.includes(query)) score = 1;
      matches.push({ entry, score });
    }
    matches.sort((a, b) =>
      b.score - a.score || a.entry.title.length - b.entry.title.length);
    status.textContent = matches.length ? `${matches.length} results` : "No results found.";
    results.replaceChildren();
    for (const { entry } of matches.slice(0, 20)) {
      const item = document.createElement("li");
      const link = document.createElement("a");
      link.href = new URL(entry.location, siteUrl);
      link.textContent = entry.title;
      const context = document.createElement("span");
      context.textContent = entry.location.startsWith("reference/") ? "C++ API" : "Guide";
      const detail = document.createElement("div");
      detail.append(link);
      if (entry.summary) {
        const summary = document.createElement("p");
        summary.textContent = entry.summary;
        detail.append(summary);
      }
      item.append(detail, context);
      results.append(item);
    }
    if (matches.length > 20) status.textContent += ". Showing the first 20.";
  } catch {
    if (input.value === value) status.textContent = "Search is unavailable. Try again.";
  }
}

function openSearch() {
  dialog.showModal();
  input.focus();
  search();
}
searchButton.hidden = false;
searchButton.addEventListener("click", openSearch);
input.addEventListener("input", search);
document.addEventListener("keydown", (event) => {
  if (event.key === "/" && !event.altKey && !event.ctrlKey && !event.metaKey &&
      !dialog.open && !event.target.matches("input, textarea, select, [contenteditable]")) {
    event.preventDefault();
    openSearch();
  }
});
