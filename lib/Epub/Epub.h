#pragma once
#include <functional>

/**
 * @file Epub.h
 * @brief Public interface and types for Epub.
 */

#include <Print.h>

#include <memory>
#include <string>
#include <vector>

#include "Epub/BookMetadataCache.h"
#include "Epub/parsers/CssParser.h"

struct ZipCentralDirIndex;

class Epub {
 private:
  /** Out-of-line deleter so this header doesn't need ZipFile.h (not on every includer's include path). */
  struct ZipIndexDeleter {
    void operator()(ZipCentralDirIndex* index) const;
  };

  std::string tocNcxItem;
  std::string tocNavItem;
  std::string filepath;
  std::string contentBasePath;
  std::string cachePath;
  mutable int progressSpine_ = -1;
  mutable size_t progressStart_ = 0, progressEnd_ = 0, bookSize_ = 0;
  std::unique_ptr<BookMetadataCache> bookMetadataCache;
  mutable std::unique_ptr<CssParser> parsedCssParser_;
  mutable bool parsedCssLoaded_ = false;
  /** Lazily built central-directory index so per-item zip lookups don't rescan the archive (8 B/entry). */
  mutable std::unique_ptr<ZipCentralDirIndex, ZipIndexDeleter> zipIndex_;
  ZipCentralDirIndex* zipIndex() const;

  bool findContentOpfFile(std::string* contentOpfFile) const;
  bool parseContentOpf(BookMetadataCache::BookMetadata& bookMetadata);
  bool parseTocNcxFile() const;
  bool parseTocNavFile() const;
  std::string parsedCssCachePath() const;
  bool loadParsedCssCache() const;
  bool saveParsedCssCache() const;

 public:
  explicit Epub(std::string filepath, const std::string& oldCacheDir = "") : filepath(std::move(filepath)) {
    std::string hash = std::to_string(std::hash<std::string>{}(this->filepath));
    cachePath = "/.metadata/epub/" + hash;
  }

  ~Epub() = default;

  /** Loads book.bin from cache; on success returns immediately without re-parsing OPF/TOC/CSS. */
  bool load(bool buildIfMissing = true);
  /** Fast metadata-cache probe. Does not parse the EPUB or build missing cache files. */
  bool hasMetadataCache() const;
  bool isLoaded() const;
  // Only derived data may be removed by automatic recovery or file replacement.
  bool clearCache();
  static bool clearGeneratedFiles(const std::string& cachePath);
  bool deleteAllBookData();
  void setupCacheDir() const;

  std::string getCacheImgPath(const std::string& internalHref) const;
  bool extractItemToPath(const std::string& itemHref, const std::string& outPath, size_t chunkSize = 2048) const;
  bool extractAndConvertImageFullScreen(const std::string& itemHref, const std::string& outBmpPath, int targetW,
                                        int targetH, bool cropToFill) const;
  bool extractAndConvertImage(const std::string& itemHref, const std::string& outBmpPath, int targetW = 0,
                              int targetH = 0) const;

  const std::string& getCachePath() const;
  const std::string& getPath() const;
  const std::string& getTitle() const;
  const std::string& getAuthor() const;
  const std::string& getLanguage() const;
  std::string& getBasePath() { return contentBasePath; }

  std::string getCoverBmpPath(bool cropped = false) const;
  std::string getCoverJpegPath(bool cropped = false) const;
  std::string getCoverItemHref() const;
  bool extractCoverItemToPath(const std::string& outPath) const;
  bool generateCoverBmp(bool cropped = false) const;
  std::string getThumbBmpPath() const;
  std::string getThumbJpegPath() const;
  std::string getSmallThumbBmpPath() const;
  /**
   * @param skipCoverFallback When true, skip the "extract the cover image fresh and resize it" fallback -
   * the caller already knows cover extraction just failed for this book, so retrying the same zip entry
   * here would only waste time re-failing. The packaged META-INF/thumbnail.jpg path is independent of the
   * cover and is still tried either way.
   */
  bool generateThumbBmp(bool skipCoverFallback = false) const;

  uint8_t* readItemContentsToBytes(const std::string& itemHref, size_t* size = nullptr,
                                   bool trailingNullByte = false) const;
  bool readItemContentsToStream(const std::string& itemHref, Print& out, size_t chunkSize,
                                const std::function<bool()>& shouldAbort = nullptr) const;
  bool getItemSize(const std::string& itemHref, size_t* size) const;

  int getSpineItemsCount() const;
  BookMetadataCache::SpineEntry getSpineItem(int spineIndex) const;
  int getTocItemsCount() const;
  BookMetadataCache::TocEntry getTocItem(int tocIndex) const;
  int getSpineIndexForTocIndex(int tocIndex) const;
  int getTocIndexForSpineIndex(int spineIndex) const;
  int getSpineIndexForTextReference() const;
  /** First spine suitable for reading when opening a book (guide text ref, else TOC, else first HTML spine). */
  int getSpineIndexForInitialOpen() const;

  int getCssItemsCount() const;
  BookMetadataCache::CssEntry getCssItem(int cssIndex) const;
  std::string getCssContent(const std::string& cssPath) const;
  std::vector<std::string> getAllCssPaths() const;
  std::string getCombinedCss() const;
  /** Parsed book-level CSS dictionary shared by every chapter parser. Null when heap is too low. */
  const CssParser* getParsedCssParser(const CssParser::UsageFilter* usageFilter = nullptr) const;
  /** Releases the parsed CSS dictionary heap after a section build; the SD binary cache remains available. */
  void releaseParsedCssParser() const;

  size_t getCumulativeSpineItemSize(int spineIndex) const;
  size_t getBookSize() const;
  float calculateProgress(int currentSpineIndex, float currentSpineRead) const;
};
