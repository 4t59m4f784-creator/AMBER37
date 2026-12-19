function preserveSection() {
  for (const anchor of document.querySelectorAll('.langs a')) {
    anchor.hash = location.hash
  }
}
preserveSection()
window.addEventListener('hashchange', preserveSection)
