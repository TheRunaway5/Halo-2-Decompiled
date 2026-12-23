#include "halo2/theater_film.hpp"
#include "runtime/continuation_wire.hpp"
#include <zlib.h>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>

namespace halo2 {
namespace {
namespace fs=std::filesystem;
using namespace std::chrono;
using ImageBytes=std::vector<std::uint8_t>;
void require(bool good) { if(!good)throw FormatError("Invalid Theater screenshot or description"); }
std::size_t pixels(unsigned w,unsigned h) {
  require(w && h && w<=16384 && h<=16384 && std::uint64_t(w)*h<=36'000'000);
  return std::size_t(w)*h;
}
void be32(ImageBytes &bytes,unsigned n) {
  for(int bit:{24,16,8,0})bytes.push_back(std::uint8_t(n>>bit));
}
void chunk(ImageBytes &bytes,std::string_view type,const ImageBytes &body) {
  be32(bytes,body.size());
  const auto at=bytes.size();
  bytes.insert(bytes.end(),type.begin(),type.end());
  bytes.insert(bytes.end(),body.begin(),body.end());
  be32(bytes,crc32(0,bytes.data()+at,4+body.size()));
}
const ImageBytes signature{137,80,78,71,13,10,26,10};
ImageBytes encode(const TheaterImage &image) {
  ImageBytes bytes=signature,header;
  be32(header,image.width);be32(header,image.height);
  header.insert(header.end(),{8,2,0,0,0});
  chunk(bytes,"IHDR",header);
  ImageBytes rows(3*pixels(image.width,image.height)+image.height);
  auto output=rows.data();
  auto it=image.rgba.begin();
  for(unsigned y=0;y<image.height;++y) {
    *output++=0;
    for(unsigned x=0;x<image.width;++x,it+=4,output+=3)std::copy_n(it,3,output);
  }
  uLongf n=compressBound(rows.size());
  ImageBytes compressed(n);
  require(compress2(compressed.data(),&n,rows.data(),rows.size(),Z_BEST_SPEED)==Z_OK);
  compressed.resize(n);
  chunk(bytes,"IDAT",compressed);chunk(bytes,"IEND",{});
  return bytes;
}
// The gallery accepts the recorder's exact RGB8 PNG subset. Reject unknown
// chunks, oversized dimensions and trailing bytes before allocating textures.
TheaterImage decode(std::ifstream &file) {
  auto read=[&](std::span<std::uint8_t> dst) {
    require(bool(file.read(reinterpret_cast<char*>(dst.data()),dst.size())));
  };
  auto number=[](std::span<const std::uint8_t> n) {
    unsigned value=0;
    for(auto byte:n)value=(value<<8)|byte;
    return value;
  };
  ImageBytes sig(8);read(sig);require(sig==signature);
  auto part=[&](std::string_view type,unsigned limit) {
    ImageBytes n(4);read(n);auto count=number(n);require(count<=limit);
    ImageBytes body(count+4);read(body);read(n);
    require(std::equal(type.begin(),type.end(),body.begin()) && number(n)==crc32(0,body.data(),body.size()));
    body.erase(body.begin(),body.begin()+4);
    return body;
  };
  auto header=part("IHDR",13);
  require(header.size()==13 && std::equal(header.begin()+8,header.end(),ImageBytes{8,2,0,0,0}.begin()));
  TheaterImage image{number(std::span(header).first(4)),number(std::span(header).subspan(4,4)),{}};
  auto count=pixels(image.width,image.height);
  uLongf size=count*3+image.height;
  auto compressed=part("IDAT",compressBound(size));
  part("IEND",0);
  require(file.peek()==EOF);
  ImageBytes rows(size);
  uLong used=compressed.size();
  require(uncompress2(rows.data(),&size,compressed.data(),&used)==Z_OK && size==rows.size() && used==compressed.size());
  image.rgba.resize(count*4,255);
  auto out=image.rgba.begin();
  auto src=rows.begin();
  for(unsigned y=0;y<image.height;++y) {
    require(*src++==0);
    for(unsigned x=0;x<image.width;++x,out+=4,src+=3)std::copy_n(src,3,out);
  }
  return image;
}
fs::path metadata(fs::path file) { return file+=".info"; }
void validate_text(std::string_view s,unsigned max) {
  require(s.size()<=max && std::ranges::none_of(s,[](unsigned char c){return c<32 || c==127;}));
}
void describe(TheaterEntry &e) {
  const auto file=metadata(e.path);
  std::error_code ec;
  if(!fs::is_regular_file(fs::symlink_status(file,ec)) || fs::file_size(file,ec)>256)return;
  std::ifstream in(file,std::ios::binary);
  std::string name,description;
  if(std::getline(in,name) && std::getline(in,description)) {
    try {validate_text(name,48);validate_text(description,160);}
    catch(const FormatError &) { return; }
    e.name=name;e.description=description;
  }
}
struct Staging {
  fs::path root;
  explicit Staging(fs::path target):root(target+=".writing") {
    if(!fs::create_directory(root))throw FormatError("Another save is in progress.");
  }
  fs::path path() const {return root/"new";}
  ~Staging() {std::error_code ec;fs::remove(path(),ec);fs::remove(root,ec);}
};
}
TheaterImage load_theater_image(const fs::path &path) {
  require(fs::is_regular_file(fs::symlink_status(path)) && fs::file_size(path)<=112'000'000);
  std::ifstream file(path,std::ios::binary);
  if(file.peek()==137)return decode(file);
  TheaterImage image;
  unsigned max{};
  require(file.get()=='P' && file.get()=='6' && (file>>image.width>>image.height>>max) && max==255 && file.get()=='\n');
  const auto count=pixels(image.width,image.height);
  require(file.tellg()+std::streamoff(count*3)==std::streamoff(fs::file_size(path)));
  ImageBytes rgb(count*3);
  require(bool(file.read(reinterpret_cast<char*>(rgb.data()),rgb.size())));
  image.rgba.resize(count*4,255);
  for(std::size_t i=0;i<count;++i)std::copy_n(rgb.data()+3*i,3,image.rgba.data()+4*i);
  return image;
}
fs::path save_theater_screenshot(const fs::path &directory,const fs::path &ppm) {
  const auto bytes=encode(load_theater_image(ppm));
  const auto root=directory/"screenshots";
  require(!directory.empty());
  fs::create_directories(directory);
  require(fs::is_directory(fs::symlink_status(directory)));
  fs::create_directory(root);
  require(fs::is_directory(fs::symlink_status(root)));
  for(unsigned i=0;i<64;++i) {
    auto now=duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
    const auto target=root/("shot-"+std::to_string(now+i)+".png");
    Staging stage(target);
    std::ofstream out(stage.path(),std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());out.close();
    require(bool(out));
    std::error_code ec;
    fs::create_hard_link(stage.path(),target,ec);
    if(!ec)return target;
    if(ec!=std::errc::file_exists)throw FormatError("Could not save Theater screenshot");
  }
  throw FormatError("Could not allocate a screenshot name");
}
void edit_theater_metadata(const fs::path &path,const std::string &name,const std::string &description) {
  validate_text(name,48);validate_text(description,160);
  require(fs::is_regular_file(fs::symlink_status(path)));
  auto target=metadata(path);
  Staging stage(target);
  std::ofstream out(stage.path(),std::ios::binary);
  out<<name<<'\n'<<description<<'\n';out.close();
  require(bool(out));
  fs::rename(stage.path(),target);
}
std::vector<TheaterEntry> scan_theater_library(const fs::path &directory) {
  auto result=scan_theater_films(directory);
  if(directory.empty())return result;
  for(auto &film:result)describe(film);
  const auto root=directory/"screenshots";
  std::error_code ec;
  if(!fs::is_directory(fs::symlink_status(root,ec)))return result;
  std::vector<TheaterEntry> images;
  for(fs::directory_iterator it(root,ec); !ec && it!=fs::directory_iterator{}; it.increment(ec)) {
    auto path=it->path();
    std::error_code err;
    if(!fs::is_regular_file(it->symlink_status(err)) || (path.extension()!=".png" && path.extension()!=".ppm"))continue;
    TheaterEntry e;
    e.path=path;e.title=path.stem().string();e.screenshot=true;e.detail="Screenshot";
    describe(e);
    images.push_back(std::move(e));
  }
  std::ranges::sort(images,std::greater{},&TheaterEntry::path);
  result.insert(result.end(),std::make_move_iterator(images.begin()),std::make_move_iterator(images.end()));
  return result;
}
} // namespace halo2
