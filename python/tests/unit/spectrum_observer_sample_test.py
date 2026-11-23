"""Observer<T> for a T that is a value: a std::shared_ptr and a vector of
them (lib/spectrum_observer_sample.h; framework's
Observer<shared_ptr<NamedSpectrum>>; framework_prototype_plan.md P6 item
1). The python override sees the same objects C++ has."""

import copy
import gc
import pickle

import pytest

from skeleton import (
    ObserverSpectrumLikePtr,
    ObserverSpectrumLikeVector,
    SpectrumLike,
    SpectrumListSource,
    SpectrumSource,
)


class Recorder(ObserverSpectrumLikePtr):
    def __init__(self):
        super().__init__()
        self.seen = []

    def notify_update(self, Observed_object):
        self.seen.append(Observed_object)


class ListRecorder(ObserverSpectrumLikeVector):
    def __init__(self):
        super().__init__()
        self.seen = []

    def notify_update(self, Observed_object):
        # The C++ vector itself (opaque), not a copy: keep its elements.
        self.seen.append(list(Observed_object))
        self.vec = Observed_object


def test_shared_ptr_observer_same_object():
    src = SpectrumSource()
    r = Recorder()
    src.add_observer(r)
    s = src.produce("a")
    src.produce("b")
    assert [x.name for x in r.seen] == ["a", "b"]
    assert r.seen[0] is s
    assert r.seen[1] is src.last
    assert type(r.seen[0]) is SpectrumLike


def test_vector_observer_same_objects():
    src = SpectrumListSource()
    r = ListRecorder()
    src.add_observer(r)
    v = src.produce(["x", "y"])
    assert [x.name for x in r.seen[0]] == ["x", "y"]
    assert r.seen[0][0] is v[0]
    assert r.seen[0][1] is src.last[1]


def test_observer_kept_alive_only_by_python():
    """The Observable holds a weak_ptr: an observer python drops is gone."""
    src = SpectrumSource()
    r = Recorder()
    src.add_observer(r)
    assert src.number_observer == 1
    del r
    gc.collect()
    src.produce("c")
    assert src.number_observer == 0


def test_kept_reference():
    src = SpectrumSource()
    r = Recorder()
    src.add_observer_and_keep_reference(r)
    seen = r.seen
    del r
    gc.collect()
    src.produce("d")
    assert [x.name for x in seen] == ["d"]


def test_exception_in_override():
    class Raising(ObserverSpectrumLikePtr):
        def notify_update(self, Observed_object):
            raise ValueError("bad spectrum")

    src = SpectrumSource()
    r = Raising()
    src.add_observer(r)
    with pytest.raises(ValueError, match="bad spectrum"):
        src.produce("e")


@pytest.mark.parametrize("cls", [SpectrumSource, SpectrumListSource])
def test_pickle_source(cls):
    src = cls()
    src.produce("p" if cls is SpectrumSource else ["p", "q"])
    for r in (pickle.loads(pickle.dumps(src)), copy.deepcopy(src)):
        if cls is SpectrumSource:
            assert r.last.name == "p"
        else:
            assert [x.name for x in r.last] == ["p", "q"]
