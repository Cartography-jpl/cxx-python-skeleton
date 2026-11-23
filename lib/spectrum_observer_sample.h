#pragma once
#include "observer.h"
#include "printable.h"
#include <memory>
#include <string>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  Observers of a value instead of the observed object
  (framework_prototype_plan.md P6 item 1): framework's forward models are
  Observable<std::shared_ptr<NamedSpectrum>> and its radiative transfer
  Observable<std::vector<std::shared_ptr<NamedSpectrum>>>, and python
  subclasses Observer of those. A python override of notify_update gets
  the same spectrum objects C++ has.

  Thread safety: as for a standard library type.
*******************************************************************/

class SpectrumLike : public Printable<SpectrumLike> {
public:
  explicit SpectrumLike(std::string Name) : name_(std::move(Name)) {}
  const std::string& name() const { return name_; }
  virtual void print(std::ostream& Os) const { Os << "SpectrumLike " << name_; }
private:
  std::string name_;
  SpectrumLike() = default;
  SKELETON_SERIALIZABLE();
};

using SpectrumLikePtr = std::shared_ptr<SpectrumLike>;
using SpectrumLikeVector = std::vector<std::shared_ptr<SpectrumLike>>;
}

SKELETON_EXPORT_KEY(SpectrumLike);
SKELETON_EXPORT_OBSERVER_KEY2(SpectrumLikePtr,
                              std::shared_ptr<Skeleton::SpectrumLike>);
SKELETON_EXPORT_OBSERVER_KEY2(
    SpectrumLikeVector, std::vector<std::shared_ptr<Skeleton::SpectrumLike>>);

namespace Skeleton {
//-----------------------------------------------------------------------
/// Notifies its observers with each spectrum it makes (framework's
/// StandardForwardModel).
//-----------------------------------------------------------------------

class SpectrumSource : public Printable<SpectrumSource>,
                       public Observable<SpectrumLikePtr> {
public:
  SpectrumSource() = default;
  void add_observer(Observer<SpectrumLikePtr>& Obs) override
  {
    add_observer_do(Obs);
  }
  void remove_observer(Observer<SpectrumLikePtr>& Obs) override
  {
    remove_observer_do(Obs);
  }

  //-----------------------------------------------------------------------
  /// Make a spectrum, keep it, and pass it to the observers.
  //-----------------------------------------------------------------------

  SpectrumLikePtr produce(const std::string& Name)
  {
    last_ = std::make_shared<SpectrumLike>(Name);
    notify_update_do(last_);
    return last_;
  }

  //-----------------------------------------------------------------------
  /// The last spectrum made.
  //-----------------------------------------------------------------------

  const SpectrumLikePtr& last() const { return last_; }
  virtual void print(std::ostream& Os) const { Os << "SpectrumSource"; }
private:
  SpectrumLikePtr last_;
  SKELETON_SERIALIZABLE();
};

//-----------------------------------------------------------------------
/// Notifies its observers with a vector of spectra (framework's
/// RadiativeTransferFixedStokesCoefficient).
//-----------------------------------------------------------------------

class SpectrumListSource : public Printable<SpectrumListSource>,
                           public Observable<SpectrumLikeVector> {
public:
  SpectrumListSource() = default;
  void add_observer(Observer<SpectrumLikeVector>& Obs) override
  {
    add_observer_do(Obs);
  }
  void remove_observer(Observer<SpectrumLikeVector>& Obs) override
  {
    remove_observer_do(Obs);
  }

  //-----------------------------------------------------------------------
  /// Make one spectrum per name, keep them, and pass the vector to the
  /// observers.
  //-----------------------------------------------------------------------

  const SpectrumLikeVector& produce(const std::vector<std::string>& Names)
  {
    last_.clear();
    for(const auto& n : Names)
      last_.push_back(std::make_shared<SpectrumLike>(n));
    notify_update_do(last_);
    return last_;
  }

  //-----------------------------------------------------------------------
  /// The last spectra made.
  //-----------------------------------------------------------------------

  const SpectrumLikeVector& last() const { return last_; }
  virtual void print(std::ostream& Os) const { Os << "SpectrumListSource"; }
private:
  SpectrumLikeVector last_;
  SKELETON_SERIALIZABLE();
};
}

SKELETON_EXPORT_KEY(SpectrumSource);
SKELETON_EXPORT_KEY(SpectrumListSource);
