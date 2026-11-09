// Probe (2026-11-09, code_review_2026-11-09_fresh_look.md section 9): a
// serialize() body written by C++26 reflection, feeding Boost archives.
// Not part of the build. Needs gcc 16:
//   g++ -std=c++26 -freflection reflection_serialize_probe.cc -lboost_serialization
// Tried with conda-forge gcc 16.2.0 and Boost 1.92: it writes the same XML
// layout as a hand-written list of SKELETON_NVP_(member), and reads it back.
#include <meta>
#include <string>
#include <string_view>
#include <vector>
#include <sstream>
#include <iostream>
#include <boost/archive/polymorphic_xml_oarchive.hpp>
#include <boost/archive/polymorphic_xml_iarchive.hpp>
#include <boost/serialization/nvp.hpp>
#include <boost/serialization/vector.hpp>
#include <boost/serialization/string.hpp>

// Archive element name of a member: its name without the trailing "_".
consteval const char* nvp_name(std::meta::info M)
{
  std::string_view n = std::meta::identifier_of(M);
  if(n.ends_with('_'))
    n.remove_suffix(1);
  return std::define_static_string(n);
}

// serialize() for any class: every non-static data member, in
// declaration order.
template<class Archive, class T> void reflect_serialize(Archive& ar, T& V)
{
  constexpr auto ctx = std::meta::access_context::unchecked();
  template for(constexpr auto m :
               std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
    ar& boost::serialization::make_nvp(nvp_name(m), V.[:m:]);
}

class CameraLike {
public:
  CameraLike() = default;
  CameraLike(double F, int N, std::string Nm) : focal_length_(F), number_band_(N), name_(std::move(Nm)) {}
  bool operator==(const CameraLike&) const = default;
private:
  double focal_length_ = 0;
  int number_band_ = 0;
  std::string name_;
  std::vector<int> band_{1, 2, 3};
  friend class boost::serialization::access;
  template<class Archive> void serialize(Archive& ar, const unsigned int) { reflect_serialize(ar, *this); }
};

int main()
{
  CameraLike c(123.5, 4, "cam"), c2;
  std::ostringstream os;
  {
    boost::archive::polymorphic_xml_oarchive oa(os);
    oa << boost::serialization::make_nvp("obj", c);
  }
  std::cout << os.str();
  std::istringstream is(os.str());
  boost::archive::polymorphic_xml_iarchive ia(is);
  ia >> boost::serialization::make_nvp("obj", c2);
  std::cout << "round trip equal: " << (c == c2) << "\n";
}
