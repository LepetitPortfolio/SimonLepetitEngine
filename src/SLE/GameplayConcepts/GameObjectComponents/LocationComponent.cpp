#include "LocationComponent.h"
#include "../GameObjectBase.h"


LocationComponent::LocationComponent(Transform _LocalTransform)
{
	m_LocalTransform = _LocalTransform;
}

LocationComponent::~LocationComponent()
{
	m_GameObjectParent = nullptr;
}


void LocationComponent::Init(GameObjectBase* _GameObjectParent)
{
	if (_GameObjectParent)
	{
		m_GameObjectParent = _GameObjectParent;
		m_WorldTransform.SetPosition(m_LocalTransform.GetPosition() + m_GameObjectParent->GetTransform()->GetPosition());
		m_WorldTransform.SetRotation(m_LocalTransform.GetRotation() + m_GameObjectParent->GetTransform()->GetRotation());
		m_WorldTransform.SetScale(m_LocalTransform.GetScale() * m_GameObjectParent->GetTransform()->GetScale());
	}
}

void LocationComponent::Desinit()
{
}

void LocationComponent::Update()
{
	m_WorldTransform = m_LocalTransform;
	if (m_GameObjectParent)
	{
		m_WorldTransform += *m_GameObjectParent->GetTransform();
	}
}

void LocationComponent::EnabledAction()
{
}

void LocationComponent::DisableAction()
{
}
