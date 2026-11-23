#pragma once
#include "printable.h"
#include "skeleton_exception.h"
#include "with_parameter_like.h"
#include <memory>
#include <string>
#include <utility>

namespace Skeleton {
/****************************************************************/ /**
  A second level virtual base below WithParameterLike, like geocal's
  WithParameterNested.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/
class NestedLike : public virtual WithParameterLike {
public:
  virtual std::string nested_name() const { return "NestedLike"; }
private:
  SKELETON_SERIALIZABLE();
};

/****************************************************************/ /**
  The other side of the diamond, like geocal's ImageGroundConnection.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/
class RootLike : public virtual GenericObject {
public:
  virtual std::string root_name() const = 0;
private:
  SKELETON_SERIALIZABLE();
};

/****************************************************************/ /**
  A virtual diamond, like geocal's IgcRollingShutter and IgcArray, or
  framework's classes with virtual public StateVectorObserver.
  GenericObject is reached through RootLike, NestedLike ->
  WithParameterLike and Printable, all virtual.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/
class Diamond : public virtual RootLike,
                public virtual NestedLike,
                public Printable<Diamond> {
public:
  Diamond(std::string Name, double P0, double P1)
    : name_(std::move(Name)), p_(2)
  {
    p_ = P0, P1;
  }
  std::string root_name() const override { return "Diamond " + name_; }
  std::string nested_name() const override { return "Diamond nested " + name_; }
  blitz::Array<double, 1> parameter() const override { return p_.copy(); }
  void parameter(const blitz::Array<double, 1>& Parm) override
  {
    p_.reference(Parm.copy());
  }
  const std::string& name() const { return name_; }
  virtual void print(std::ostream& Os) const { Os << "Diamond " << name_; }
protected:
  Diamond() = default;
private:
  std::string name_;
  blitz::Array<double, 1> p_;
  SKELETON_SERIALIZABLE();
};

/****************************************************************/ /**
  A director class deep in the virtual diamond, like framework's
  ObservationSvImpBase and GenericStateImpBase
  (framework_prototype_plan.md P6 item 3): python subclasses it and
  overrides functions declared in the virtual bases (root_name,
  nested_name, parameter) and its own pure virtual function (weight),
  and C++ calls them through each base.

  Thread safety: as for a standard library type.
*******************************************************************/
class DiamondDirector : public Diamond {
public:
  DiamondDirector(std::string Name, double P0, double P1)
    : Diamond(std::move(Name), P0, P1)
  {
  }

  //-----------------------------------------------------------------------
  /// What a subclass computes.
  //-----------------------------------------------------------------------

  virtual double weight() const = 0;

  //-----------------------------------------------------------------------
  /// weight() times parameter_sum(), C++ calling both virtual functions.
  //-----------------------------------------------------------------------

  double weighted_sum() const { return weight() * parameter_sum(); }
  void print(std::ostream& Os) const override { Os << "DiamondDirector"; }
protected:
  DiamondDirector() = default;
private:
  SKELETON_SERIALIZABLE();
};

/****************************************************************/ /**
  Return a Diamond as each of its bases, and take each base as an
  argument.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/
class VirtualDiamondExample : public Printable<VirtualDiamondExample> {
public:
  explicit VirtualDiamondExample(std::shared_ptr<Diamond> D) : d_(std::move(D))
  {
  }
  const std::shared_ptr<Diamond>& diamond() const { return d_; }
  std::shared_ptr<RootLike> as_root() const { return d_; }
  std::shared_ptr<NestedLike> as_nested() const { return d_; }
  std::shared_ptr<WithParameterLike> as_with_parameter() const { return d_; }
  std::shared_ptr<GenericObject> as_generic() const { return d_; }
  static std::string root_name(const std::shared_ptr<RootLike>& R)
  {
    if(!R)
      throw Exception("VirtualDiamondExample::root_name: R is null");
    return R->root_name();
  }
  static std::string nested_name(const std::shared_ptr<NestedLike>& N)
  {
    if(!N)
      throw Exception("VirtualDiamondExample::nested_name: N is null");
    return N->nested_name();
  }
  static double parameter_sum(const std::shared_ptr<WithParameterLike>& P)
  {
    if(!P)
      throw Exception("VirtualDiamondExample::parameter_sum: P is null");
    return P->parameter_sum();
  }
  virtual void print(std::ostream& Os) const { Os << "VirtualDiamondExample"; }
private:
  std::shared_ptr<Diamond> d_;
};
}

SKELETON_EXPORT_KEY(NestedLike);
SKELETON_EXPORT_KEY(RootLike);
SKELETON_EXPORT_KEY(Diamond);
SKELETON_EXPORT_KEY(DiamondDirector);
