try {
  const theme = localStorage.getItem("hum-theme");
  if (theme === "light" || theme === "dark") {
    document.documentElement.dataset.theme = theme;
  }
} catch {
  // The stylesheet follows the system theme if storage is unavailable.
}
