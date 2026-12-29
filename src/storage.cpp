#include "vx.hpp"
#include <openssl/sha.h>
namespace vx {
string hashBytes(const string &bytes) {
  unsigned char digest[32];
  require(SHA256(reinterpret_cast<const unsigned char *>(bytes.data()),
                 bytes.size(), digest) != nullptr,
          "SHA failure");
  string hex;
  for (auto b : digest) {
    const char *digits = "0123456789abcdef";
    hex += digits[b >> 4];
    hex += digits[b & 15];
  }
  return hex;
}
bool validId(string id) {
  return id.size() == 64 &&
         id.find_first_not_of("0123456789abcdef") == string::npos;
}
void component(string name) {
  string lower = name;
  for (char &c : lower) {
    require((unsigned char)c >= 32, "control character");
    c = char(std::tolower((unsigned char)c));
  }
  auto stem = lower.substr(0, lower.find('.'));
  require(stem != "con" && stem != "prn" && stem != "aux" && stem != "nul" &&
              !(stem.size() == 4 &&
                (stem.substr(0, 3) == "com" || stem.substr(0, 3) == "lpt") &&
                std::isdigit((unsigned char)stem[3])),
          "reserved device name");
  require(!name.empty() && name.size() < 256 && lower != ".versionx" &&
              name.back() != '.' && name.back() != ' ' &&
              name.find_first_of("/\\:*?\"<>|") == string::npos,
          "unsafe path component: " + name);
}
Path objectPath(const Repo &r, string id) {
  require(validId(id), "invalid object id");
  auto dir = r.meta / "objects" / id.substr(0, 2);
  require(!fs::is_symlink(dir), "unsafe object directory");
  return dir / id.substr(2);
}
string put(const Repo &r, string type, const string &body) {
  string bytes = type + " " + std::to_string(body.size()) + "\n" + body;
  require(bytes.size() <= 134217728, "object exceeds 128 MiB");
  auto id = hashBytes(bytes);
  auto p = objectPath(r, id);
  if (fs::exists(p))
    require(read(p) == bytes, "corrupt existing object");
  else
    write(p, bytes);
  return id;
}
string get(const Repo &r, string id, string type) {
  auto bytes = read(objectPath(r, id));
  require(hashBytes(bytes) == id, "corrupt object " + id);
  auto pos = bytes.find('\n');
  require(pos != string::npos &&
              bytes.substr(0, pos) ==
                  type + " " + std::to_string(bytes.size() - pos - 1),
          "invalid " + type);
  return bytes.substr(pos + 1);
}
string tree(const Repo &r, const Map &files) {
  Map entries;
  std::map<string, Map> dirs;
  for (auto &[path, id] : files) {
    auto i = path.find('/');
    auto key = path.substr(0, i);
    component(key);
    if (i == string::npos) {
      require(validId(id), "bad blob");
      entries[key] = "b" + id;
    } else
      dirs[key][path.substr(i + 1)] = id;
  }
  for (auto &[key, children] : dirs)
    require(entries.emplace(key, "t" + tree(r, children)).second,
            "file/directory collision");
  return put(r, "tree", encode(entries));
}
Map flatten(const Repo &r, string id, int depth) {
  require(depth < 128, "tree too deep");
  Map files;
  auto body = get(r, id, "tree");
  auto entries = parse(body);
  require(encode(entries) == body, "noncanonical tree");
  for (auto &[name, value] : entries) {
    component(name);
    require(value.size() == 65 && validId(value.substr(1)), "invalid entry");
    if (value.front() == 'b')
      files[name] = value.substr(1);
    else {
      require(value.front() == 't', "invalid type");
      for (auto &[path, blob] : flatten(r, value.substr(1), depth + 1))
        files[name + "/" + path] = blob;
    }
  }
  return files;
}
} // namespace vx
