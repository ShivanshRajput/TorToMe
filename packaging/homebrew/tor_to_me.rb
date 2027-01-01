# Template formula for a Homebrew Tap repo:
#   1. Create GitHub repo: ShivanshRajput/homebrew-tor_to_me
#   2. Copy this file to:   Formula/tor_to_me.rb
#   3. Replace REPLACE_WITH_TARBALL_SHA256 using:
#        curl -sL https://github.com/ShivanshRajput/TorToMe/archive/refs/tags/v0.3.1.tar.gz | shasum -a 256
#   4. Users install with:
#        brew install ShivanshRajput/tor_to_me/tor_to_me

class TorToMe < Formula
  desc "Lightweight interactive terminal BitTorrent client"
  homepage "https://github.com/ShivanshRajput/TorToMe"
  url "https://github.com/ShivanshRajput/TorToMe/archive/refs/tags/v0.3.1.tar.gz"
  sha256 "REPLACE_WITH_TARBALL_SHA256"
  license "MIT"

  depends_on "cmake" => :build
  depends_on "pkg-config" => :build
  depends_on "boost"
  depends_on "libtorrent-rasterbar"

  def install
    system "cmake", "-S", ".", "-B", "build", *std_cmake_args
    system "cmake", "--build", "build"
    system "cmake", "--install", "build"
  end

  test do
    assert_match "tor_to_me options", shell_output("#{bin}/tor_to_me --help")
  end
end
